// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 29: the third audit's hand cases p4fa.cpp (reviews/audit-entries-3/var/), run by both engines; `//@ W` marks
// wrong code, `//@ C` correct code. F-A and F-B cases are reported by both engines.
// F-A characterization: which const objects lose the view.
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
struct CS { DMibStaticStorage TV m_p = &gc_C; };
extern CS const &g_rcs;
CS &fg_GetS();
CS const &fg_GetConstS();
//@ W a1-const-ref-param
void a1(CS const &_s, char const *_pL) { TV *p = &const_cast<CS &>(_s).m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
//@ W a2-const-ref-local-of-nonconst
void a2(CS &_s, char const *_pL) { CS const &rc = _s; TV *p = &const_cast<CS &>(rc).m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
//@ W a3-static-cast-to-const-then-unconst
void a3(CS &_s, char const *_pL) { TV *p = &const_cast<CS &>(static_cast<CS const &>(_s)).m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
//@ W a4-global-const-ref
void a4(char const *_pL) { TV *p = &const_cast<CS &>(g_rcs).m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
//@ W a5-call-result-const
void a5(char const *_pL) { TV *p = &const_cast<CS &>(fg_GetConstS()).m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
//@ W a6-const-pointer-param
void a6(CS const *_ps, char const *_pL) { TV *p = &const_cast<CS *>(_ps)->m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
//@ W a7-const-pointer-local-of-nonconst
void a7(CS &_s, char const *_pL) { CS const *pc = &_s; TV *p = &const_cast<CS *>(pc)->m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
//@ W a8-const-ref-param-given
void fg_Take(TV *_p);
void a8(CS const &_s) { fg_Take(&const_cast<CS &>(_s).m_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:33: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:33: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
//@ C end
void c() {}
