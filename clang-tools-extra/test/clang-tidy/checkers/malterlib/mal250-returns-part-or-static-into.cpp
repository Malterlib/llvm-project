// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// What is put into what a function declared DMibReturnsPartOrStatic() gives is put where it can stay (R410 (b)): the result can be an object with
// static storage, whatever it was given. With DMibReturnsPart() it is the source's. W: reported; C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CS { int m_n; }; struct CH { CS const *m_p; CH *m_pN; };
#define FORMS(Name, WORD) struct CSlot##Name { CH m_h; WORD CH &f_H(); }; CH &fg_H##Name(WORD CH &_h); CH *fg_HP##Name(WORD CH *_h); CS const *&fg_P##Name(WORD CH &_h);
FORMS(E, DMibReturnsPartOrStatic()) FORMS(P, DMibReturnsPart())
void a01() { CS l; CH h; fg_HE(h).m_p = &l; } // W can be a static object
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a02() { CS l; CSlotE h; h.f_H().m_p = &l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a03() { CS l; CH h; fg_HPE(&h)->m_p = &l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a04() { CS l; CH h; fg_PE(h) = &l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a05() { CS l; CH h; CH &r = fg_HE(h); r.m_p = &l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a06(CS const &_s) { CH h; fg_HE(h).m_p = &_s; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_s' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void a07() { CS l; CH h; fg_HE(h) = CH{&l, nullptr}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'l' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it
void a08() { CS l; CH h; h.m_p = &l; int n = fg_HE(h).m_p->m_n; } // C read
void a09() { CS l; CH h; fg_HE(fg_HE(h)).m_p = &l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a10() { static CS s; CH h; fg_HE(h).m_p = &s; } // C
void a11() { CS l; CH h; auto f = [&] { fg_HE(h).m_p = &l; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a12() { CS l; CH h; for (int i = 0; i < 2; ++i) { CH &r = i ? fg_HE(h) : h; r.m_p = &l; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void p01() { CS l; CH h; fg_HP(h).m_p = &l; } // C put into the source
void p02() { CS l; CSlotP h; h.f_H().m_p = &l; } // C put into the source
void p03() { CS l; CH h; fg_HPP(&h)->m_p = &l; } // C put into the source
void p04() { CS l; CH h; fg_PP(h) = &l; } // C put into the source
void p05() { CS l; CH h; CH &r = fg_HP(h); r.m_p = &l; } // C put into the source
void p06(CS const &_s) { CH h; fg_HP(h).m_p = &_s; } // C put into the source
void p07() { CS l; CH h; fg_HP(h) = CH{&l, nullptr}; } // C put into the source
void p08() { CS l; CH h; h.m_p = &l; int n = fg_HP(h).m_p->m_n; } // C read
void p09() { CS l; CH h; fg_HP(fg_HP(h)).m_p = &l; } // C put into the source
void p10() { static CS s; CH h; fg_HP(h).m_p = &s; } // C
void p11() { CS l; CH h; auto f = [&] { fg_HP(h).m_p = &l; }; f(); } // C put into the source
void p12() { CS l; CH h; for (int i = 0; i < 2; ++i) { CH &r = i ? fg_HP(h) : h; r.m_p = &l; } } // C put into the source
