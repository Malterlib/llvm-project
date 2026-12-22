// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-everything
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs -Wno-everything

// A closure's parameter that is given on to a pointer to const isn't kept there: a string that is assigned it copies. With the option KeptConstParameters off and on (W|C: off|on). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
struct CS1 { char *m_p; CS1(); CS1(char const *); CS1(CS1 const &); ~CS1(); CS1 &operator = (CS1 const &); CS1 &operator = (char const *); void f_Add(char const *); char const *f_GetStr() const; };
struct CSv { char const *m_p; CSv(); CSv(DMibKeepsArgument char const *_p); CSv &operator = (DMibKeepsArgument char const *); char const *f_GetStr() const; }; struct CSu { char const *m_p; CSu(); CSu &operator = (char const *); char const *f_GetStr() const; };
template <typename T> struct TCOpt { alignas(T) unsigned char m_a[sizeof(T)]; void f_Set(T const &); T &f_Get(); }; struct CSm { char *m_p; CSm(); void f_Set(char *); char *f_GetStr() const; };
char const *fg_Env(char const *_p); bool fg_B(); void fg_Use(char const *_p); void fg_Fill(char const **o_p, char const *_p); void fg_FillM(char **o_p, char *_p); char const *fg_NGB(DMibNotGivenBack char const *_p); inline char *g_pc; void fg_KeepG(char *_p) { g_pc = _p; }
#define T(T_, ...) auto f = [&](char const *_p, T_ &o_S) -> char const * { __VA_ARGS__ }; T_ S; char const *p = nullptr; if (fg_B()) { CS1 N; p = f(N.f_GetStr(), S); } fg_Use(p);
#define M(T_, ...) auto f = [&](char *_p, T_ &o_S) -> char * { __VA_ARGS__ }; T_ S; char *p = nullptr; if (fg_B()) { char L[4]; p = f(L, S); } fg_Use(p);
void a01() { T(CS1, o_S = _p; return o_S.f_GetStr();) } // C|C a string assigned
void a02() { T(CS1, o_S.f_Add(_p); return o_S.f_GetStr();) } // C|C a string added to
void a03() { T(CS1, CS1 t(_p); o_S = t; return o_S.f_GetStr();) } // C|C by another string
void a04() { T(CS1, o_S = fg_Env(_p); return o_S.f_GetStr();) } // C|C what a call gives, copied
void a05() { T(CS1, return fg_NGB(_p);) } // C|C declared not to give it back
void a06() { T(CSu, o_S = _p; return o_S.f_GetStr();) } // C|C a view that declares nothing: its own body is held to it
void w01() { T(CSv, o_S = _p; return o_S.f_GetStr();) } // C|W a view that declares it
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'N' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'N'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:27: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:38: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void w02() { T(CSv, CSv t(_p); return t.f_GetStr();) } // C|W a view made
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'N' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'N'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:39: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:39: warning: 't' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void w03() { T(TCOpt<char const *>, o_S.f_Set(_p); return o_S.f_Get();) } // C|W an optional: the pointer by reference
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'N' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'N'{{.*}}
void w04() { T(CS1, return _p;) } // C|W itself
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'N' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'N'{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:28: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void w05() { T(CS1, o_S = _p; return fg_Env(_p);) } // C|C by a call (known: right W)
void w06() { M(CSm, o_S.f_Set(_p); return o_S.f_GetStr();) } // C|W changeable, into the object
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void w07() { M(CSm, char *r; fg_FillM(&r, _p); return r;) } // C|W changeable, an out
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void w08() { M(CSm, fg_KeepG(_p); return g_pc;) } // C|W changeable, kept by a function
// CHECK-MESSAGES-ON: :[[@LINE-1]]:14: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
