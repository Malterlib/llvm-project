// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A copy that shares changeable state with a local holder leaves with everything the holder is given later. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CD { int m_V; ~CD(); };
struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) { } CFo(CFo const &); CFo(CFo &&); CFo &operator=(CFo const &); void operator()() const; void *m_p; };
struct CRef { CRef(); template <typename F> CRef(F &_f) : m_p(&_f) { } void *m_p; };
struct CState { CRef m_f; CD const *m_pD; };
template <typename T> struct TCVec { TCVec(); T *m_pData; int m_n; };
template <typename T> struct TCPromise { TCPromise(); TCPromise(TCPromise const &); TCPromise &operator=(TCPromise const &); void f_SetResult(DMibKeepsArgument T _v) const; TCSharedPointer<CState> m_p; };
template <typename T> struct TCPromiseD { void f_SetResult(DMibKeepsArgument T _v) const; TCSharedPointer<CState> m_p; };
struct CSh { TCSharedPointer<CState> m_p; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CDeep { CSh m_s[2]; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CVs { TCVec<TCSharedPointer<CState>> m_v; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CRaw { CState *m_p; void f_Insert(DMibKeepsArgument CFo &&_f); };
struct CNone { CRef m_f; int m_n; void f_Insert(DMibKeepsArgument CFo &&_f); };
template <typename T> struct TCHeld; struct CNamed { TCHeld<TCSharedPointer<CState>> *m_p; void f_Insert(DMibKeepsArgument CFo &&_f); };
extern TCPromise<CD const *> g_P; extern TCPromiseD<CD const *> g_PD; extern CSh g_Sh; extern CDeep g_Deep; extern CVs g_Vs; extern CRaw g_Raw; extern CNone g_None; extern CNamed g_Named; extern bool g_b;
#define INS C.f_Insert([&] { (void)L; })
void w1() { CD L; TCPromise<CD const *> P; g_P = P; P.f_SetResult(&L); } // C? limit: an address kept in a local that a written assignment copies out, silent
void w2() { CD L; TCPromiseD<CD const *> P; g_PD = P; P.f_SetResult(&L); } // W the same, copied by the compiler
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
void w3() { CD L; CSh C; g_Sh = C; INS; } // W a shared owner in it
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w4() { CD L; CDeep C; g_Deep = C; INS; } // W deeper, in an array
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w5() { CD L; CVs C; g_Vs = C; INS; } // W in a container
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w6() { CD L; CRaw C; g_Raw = C; INS; } // W by a pointer to a state that can hold it
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w7() { CD L; CNamed C; g_Named = C; INS; } // W by the arguments of what is only named
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CSh w8() { CD L; CSh C; if (g_b) return C; INS; return CSh(); } // W returned before
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w9() { CD L; CSh C; auto *p = new CSh(C); INS; (void)p; } // W constructed
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w10() { CD L; CSh C; { CSh D; D = C; g_Sh = D; } INS; } // W through another local
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void c1() { CD L; CNone C; g_None = C; INS; } // W a pointer to anything is shared (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an objec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
CNone c2() { CD L; CNone C; if (g_b) return C; INS; return CNone(); } // W a pointer to anything is shared (R113)
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or D{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
void w11() { CD L; TCPromise<CD const *> P; P.f_SetResult(&L); g_P = P; } // C? limit: an address kept in a local that a written assignment copies out, silent
struct CPc { CPc(); CPc(CPc const &); CPc &operator=(CPc const &); void f_Insert(DMibKeepsArgument CFo &&_f); TCSharedPointer<CState> m_p; }; extern CPc g_Pc;
void w12() { CD L; CPc C; g_Pc = C; INS; } // W a written copy, a closure
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
