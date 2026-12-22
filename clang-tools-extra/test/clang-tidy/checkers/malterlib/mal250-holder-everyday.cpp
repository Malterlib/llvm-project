// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Everyday uses of a local holder of a closure: what a callee does with it is told by its declaration only; declared
// DMibNotGivenBack, also changeable, it stays, and the callee's body is verified by the same list of uses (R88). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CVec { CFo m_f; int m_n = 0; CVec(); CVec(CVec const &); CVec &operator = (CVec const &); ~CVec(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); int f_Len() const; CFo const *begin() const; CFo const *end() const; void f_RunAll(this CVec const &_s); };
struct CSer { int m_n; CSer &operator << (CVec const &_v); }; struct CI { virtual int f_N() const; virtual ~CI(); }; struct CImp : CI { CVec m_v; };
inline CVec g_Vec; inline CFo g_f; inline int g_n; using FC = TCFuture<int>;
inline int fg_Count(CVec const &_v) { return _v.f_Len(); } inline void fg_RunAll(CVec const &_v) { for (auto &f : _v) f(); } inline void fg_RunM(CVec &_v) { _v.f_Run(); } inline void fg_Fill(CVec &_v, int _n) { _v.m_n = _n; } inline bool operator < (CVec const &_a, CVec const &_b) { return _a.m_n < _b.m_n; } template <typename T> bool fg_Empty(T const &_v) { return !_v.f_Len(); } inline int fg_CountD(DMibNotGivenBack CVec const &_v) { return _v.f_Len(); } inline void fg_RunD(DMibNotGivenBack CVec &_v) { _v.f_Run(); }
struct CGuard { CVec &m_r; CGuard(CVec &_r) : m_r(_r) {} ~CGuard() { m_r.f_Run(); } }; struct CGuardD { CVec &m_r; CGuardD(DMibNotGivenBack CVec &_r) : m_r(_r) {} }; // W the constructor stores it
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: 'CGuardD' is declared not to give back what '_r' is given (DMibNotGivenBack), but here it may store that argument, a part{{.*}}
#define INS C.f_Insert([&] { (void)L; })
void q01() { CD L; CVec C; INS; g_n = fg_Count(C); } // W undeclared: the callee's body isn't asked (7.5.3a, 7.5.3c); reads a number
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q02() { CD L; CVec C; INS; fg_RunAll(C); } // W undeclared: the callee's body isn't asked (7.5.3a, 7.5.3c); runs them
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q03() { CD L; CVec C; INS; fg_RunM(C); } // W undeclared: the callee's body isn't asked (7.5.3a, 7.5.3c); changeable, only runs
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q04() { CD L; CVec C; INS; fg_Fill(C, 2); } // W undeclared: the callee's body isn't asked (7.5.3a, 7.5.3c);
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q05() { CD L; CVec C; CVec D; INS; if (C < D) g_n = 1; } // W known false until 7.2.1g: compared
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q06() { CD L; CVec C; INS; if (fg_Empty(C)) g_n = 1; } // W undeclared: the callee's body isn't asked (7.5.3a, 7.5.3c); a template
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q07() { CD L; CVec C; INS; C.f_RunAll(); } // W known false until 7.2.1g: an explicit object member
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q08(CSer &_s) { CD L; CVec C; INS; _s << C; } // W undeclared: the callee's body isn't asked (7.5.3a, 7.5.3c); a stream
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q09() { CD L; CVec C; CGuard g(C); INS; } // W undeclared: the callee's body isn't asked (7.5.3a, 7.5.3c); the guard only runs it
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void q10() { CD L; CImp C; C.m_v.f_Insert([&] { (void)L; }); g_n = C.f_N(); } // W known false until 7.2.1g: a virtual call
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q11() { CD L; CVec C; INS; for (auto &f : C) f(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q12() { CD L; CVec C; INS; g_n = fg_CountD(C); fg_RunD(C); } // W known false until 7.2.1g: declared
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q13() { CD L; CVec C; INS; auto l = [&] { C.f_Run(); }; l(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q14() { CD L; CVec C; INS; CVec const &r = C; for (auto &f : r) f(); g_n = r.f_Len(); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q15() { CD L; CVec C; CGuardD g(C); INS; } // W known false until 7.2.1g: the body of the constructor that stores it is reported
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// The body of a function that declares a changeable holder not given back.
inline void fg_BodyRuns(DMibNotGivenBack CVec &_v) { _v.f_Run(); _v.m_f(); for (auto &f : _v) f(); if (_v.f_Len()) _v.m_n = 1; } // C
inline void fg_BodyPointer(DMibNotGivenBack CVec *_p) { _p->f_Run(); if (_p) _p->m_n = 1; } // C
inline void fg_BodyHandsOn(DMibNotGivenBack CVec &_v) { fg_RunD(_v); g_n = fg_CountD(_v); } // C to parameters declared so
inline void fg_BodyLocal(DMibNotGivenBack CVec &_v) { CVec C(_v.m_n ? CVec() : CVec()); C.f_Run(); _v.f_Run(); } // C
inline void fg_BodyCopies(DMibNotGivenBack CVec &_v) { g_Vec = _v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'fg_BodyCopies' is declared not to give back what '_v' is given (DMibNotGivenBack), but here it may store that argument, {{.*}}
inline void fg_BodyPart(DMibNotGivenBack CVec &_v) { g_f = _v.m_f; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'fg_BodyPart' is declared not to give back what '_v' is given (DMibNotGivenBack), but here it may store that argument, a {{.*}}
inline void fg_BodyGivesOn(DMibNotGivenBack CVec &_v) { fg_RunM(_v); } // W to an undeclared changeable parameter
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'fg_BodyGivesOn' is declared not to give back what '_v' is given (DMibNotGivenBack), but here it may store that argument,{{.*}}
inline void fg_BodyConst(DMibNotGivenBack CVec &_v) { g_n = fg_Count(_v); } // W to an undeclared parameter to const
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'fg_BodyConst' is declared not to give back what '_v' is given (DMibNotGivenBack), but here it may store that argument, a{{.*}}
inline void fg_BodyAlias(DMibNotGivenBack CVec &_v) { CVec &r = _v; fg_RunM(r); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'fg_BodyAlias' is declared not to give back what '_v' is given (DMibNotGivenBack), but here it may store that argument, a{{.*}}
inline void fg_BodyPointerOut(DMibNotGivenBack CVec *_p) { fg_RunM(*_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'fg_BodyPointerOut' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store that argume{{.*}}
inline CVec &fg_BodyReturns(DMibNotGivenBack CVec &_v) { _v.f_Run(); return _v; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'fg_BodyReturns' is declared not to give back what '_v' is given (DMibNotGivenBack), but what it returns here may be that{{.*}}
