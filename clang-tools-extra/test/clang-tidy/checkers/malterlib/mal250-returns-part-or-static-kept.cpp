// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibReturnsPartOrStatic() (R407 (b)) for who calls it, with KeptConstParameters: the result lives no longer than what the source is given has to
// be taken to: kept beyond that it is reported, whether the body is in sight or only declared. W: reported; C: clean.
#include "malterlib-actor-phase.h"
#define WORD DMibReturnsPartOrStatic()
struct CS { int m_n; CS *m_p; }; inline CS const gc_Empty{}; inline CS const *g_p; int fg_Use(CS const &_s); struct CView { CS const &m_r; };
struct CHold { CS m_s; bool m_b; WORD CS const &f_Get() const { return m_b ? m_s : gc_Empty; } // C
	WORD CS const &f_Declared() const; WORD CView f_View() const; };
CS const &fg_Get(WORD CS const &_s) { return _s.m_n ? _s : gc_Empty; } // C
CS const &fg_Declared(WORD CS const &_s); CView fg_View(WORD CS const &_s); CHold fg_Make();
void a1() { CHold l; g_p = &l.f_Get(); } // W a local's
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a2() { CHold l; g_p = &l.f_Declared(); } // W the same, only declared
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a3() { CS l; g_p = &fg_Get(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a4() { CS l; g_p = &fg_Declared(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
CS const &a5() { CHold l; return l.f_Get(); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
CS const &a6() { CHold l; return l.f_Declared(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
CS const &a7() { CS l; return fg_Declared(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
int a8() { CHold l; return fg_Use(l.f_Get()) + fg_Use(l.f_Declared()); } // C used while it lives
int a9() { auto &r = fg_Make().f_Declared(); return fg_Use(r); } // W of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void b1(CHold const &_h) { g_p = &_h.f_Declared(); } // W a parameter's
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_h' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
CS const &b2(CHold const &_h) { return _h.f_Declared(); } // W it doesn't say so itself
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_h' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
CS const &b3(WORD CHold const &_h) { return _h.f_Declared(); } // C
CS const &b4(DMibReturnsReachable() CHold const &_h) { return _h.f_Declared(); } // C
CView b5() { CS l; return fg_View(l); } // W held by a result
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
CView b6() { CHold l; return l.f_View(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
CView b7(WORD CS const &_s) { return fg_View(_s); } // C
void b8() { static CHold s; g_p = &s.f_Declared(); } // C
struct CObj { CHold m_h; CS const *f_1() const { return &m_h.f_Declared(); } // W the object's own body
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'f_1' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but it, or a part of it, is returned here; declare 'f_1' DMibReturnsPart() if the result is meant to refer to {{.*}}
	WORD CS const *f_2() const { return &m_h.f_Declared(); } // C
	void f_3() const { g_p = &m_h.f_Declared(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'f_3' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_p', which never ends; keep it only in local varia{{.*}}
