// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The everyday functions of mal250-holder-everyday.cpp with DMibNotGivenBack on their parameters: callers and bodies clean. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CVec { CFo m_f; int m_n = 0; CVec(); CVec(CVec const &); CVec &operator = (CVec const &); ~CVec(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); int f_Len() const; CFo const *begin() const; CFo const *end() const; void f_RunAll(this CVec const &_s); };
struct CSer { int m_n; CSer &operator << (DMibNotGivenBack CVec const &_v); }; struct CI { virtual int f_N() const; virtual ~CI(); }; struct CImp : CI { CVec m_v; };
inline CVec g_Vec; inline CFo g_f; inline int g_n; using FC = TCFuture<int>;
inline int fg_Count(DMibNotGivenBack CVec const &_v) { return _v.f_Len(); } inline void fg_RunAll(DMibNotGivenBack CVec const &_v) { for (auto &f : _v) f(); } inline void fg_RunM(DMibNotGivenBack CVec &_v) { _v.f_Run(); } inline void fg_Fill(DMibNotGivenBack CVec &_v, int _n) { _v.m_n = _n; } inline bool operator < (CVec const &_a, CVec const &_b) { return _a.m_n < _b.m_n; } template <typename T> bool fg_Empty(DMibNotGivenBack T const &_v) { return !_v.f_Len(); } inline int fg_CountD(DMibNotGivenBack CVec const &_v) { return _v.f_Len(); } inline void fg_RunD(DMibNotGivenBack CVec &_v) { _v.f_Run(); }
struct CGuard { CVec &m_r; CGuard(DMibNotGivenBack CVec &_r) : m_r(_r) {} ~CGuard() { m_r.f_Run(); } }; struct CGuardD { CVec &m_r; CGuardD(DMibNotGivenBack CVec &_r) : m_r(_r) {} }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'CGuard' is declared not to give back what '_r' is given (DMibNotGivenBack), but here it may store that argument, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:174: warning: 'CGuardD' is declared not to give back what '_r' is given (DMibNotGivenBack), but here it may store that argument, a part{{.*}}
#define INS C.f_Insert([&] { (void)L; })
void q01() { CD L; CVec C; INS; g_n = fg_Count(C); } // W known false until 7.2.1g: reads a number
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q02() { CD L; CVec C; INS; fg_RunAll(C); } // W known false until 7.2.1g: runs them
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q03() { CD L; CVec C; INS; fg_RunM(C); } // W known false until 7.2.1g: changeable, only runs
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q04() { CD L; CVec C; INS; fg_Fill(C, 2); } // W known false until 7.2.1g
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q05() { CD L; CVec C; CVec D; INS; if (C < D) g_n = 1; } // W known false until 7.2.1g: compared
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q06() { CD L; CVec C; INS; if (fg_Empty(C)) g_n = 1; } // W known false until 7.2.1g: a template
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q07() { CD L; CVec C; INS; C.f_RunAll(); } // W known false until 7.2.1g: an explicit object member
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q08(CSer &_s) { CD L; CVec C; INS; _s << C; } // W known false until 7.2.1g: a stream
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q09() { CD L; CVec C; CGuard g(C); INS; } // W known false until 7.2.1g: the guard only runs it
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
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
void q15() { CD L; CVec C; CGuardD g(C); INS; } // W known false until 7.2.1g: not seen: the constructor stores it: its body must be reported, the guard may keep it
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
