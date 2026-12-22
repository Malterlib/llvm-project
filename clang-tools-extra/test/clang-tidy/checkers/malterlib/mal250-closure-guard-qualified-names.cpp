// The same, of names near the listed ones.
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
thread_local int t_V; extern int *g_p; struct CT { ~CT(); };
#define RUN { _f(); return {}; }
namespace NMine { namespace NMib { template <typename F> CT fg_OnScopeExit(F &&_f) RUN struct COnScopeExitHelper { template <typename F> CT operator / (F &&_f) const RUN }; extern COnScopeExitHelper const g_H; } }
namespace NMib { template <typename F> CT fg_OnScopeExitSoon(F &&_f) RUN struct COther { template <typename F> CT operator / (F &&_f) const RUN }; extern COther const g_OnScopeExitX; struct COwn : COnScopeExitHelper { template <typename F> CT operator / (F &&_f) const RUN }; extern COwn const g_Own; namespace NIn { template <typename F> CT fg_OnScopeExit(F &&_f) RUN } }
struct CDer : NMib::COnScopeExitHelper { }; extern CDer const g_Der;
void n1() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMine::NMib::fg_OnScopeExit(Z); g_p = p; } // wrong: the qualified name in another namespace, direct
// CHECK: :[[@LINE-1]]:106: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n2() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMine::NMib::fg_OnScopeExit(Z); g_p = p; } // wrong: the qualified name in another namespace, two ways
// CHECK: :[[@LINE-1]]:184: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n3() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMine::NMib::g_H / Z; g_p = p; } // wrong: the class of the qualified name in another namespace, direct
// CHECK: :[[@LINE-1]]:96: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n4() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMine::NMib::g_H / Z; g_p = p; } // wrong: the class of the qualified name in another namespace, two ways
// CHECK: :[[@LINE-1]]:174: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n5() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMib::fg_OnScopeExitSoon(Z); g_p = p; } // wrong: a longer name in NMib, direct
// CHECK: :[[@LINE-1]]:103: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n6() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMib::fg_OnScopeExitSoon(Z); g_p = p; } // wrong: a longer name in NMib, two ways
// CHECK: :[[@LINE-1]]:181: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n7() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMib::g_OnScopeExitX / Z; g_p = p; } // wrong: a variable of a listed name, direct
// CHECK: :[[@LINE-1]]:100: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n8() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMib::g_OnScopeExitX / Z; g_p = p; } // wrong: a variable of a listed name, two ways
// CHECK: :[[@LINE-1]]:178: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n9() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMib::g_Own / Z; g_p = p; } // wrong: a derived helper with an operator of its own, direct
// CHECK: :[[@LINE-1]]:91: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n10() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMib::g_Own / Z; g_p = p; } // wrong: a derived helper with an operator of its own, two ways
// CHECK: :[[@LINE-1]]:170: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n11() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMib::NIn::fg_OnScopeExit(Z); g_p = p; } // wrong: the name one namespace deeper, direct
// CHECK: :[[@LINE-1]]:105: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n12() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMib::NIn::fg_OnScopeExit(Z); g_p = p; } // wrong: the name one namespace deeper, two ways
// CHECK: :[[@LINE-1]]:183: warning: a pointer to thread-local data is stored in the variable 'g_p'
void n13() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = g_Der / Z; g_p = p; } // right: a derived helper with the framework operator, direct
void n14() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = g_Der / Z; g_p = p; } // right: a derived helper with the framework operator, two ways
void n15() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMib::g_OnScopeExit / Z; g_p = p; } // right: the scope exit, direct
void n16() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMib::g_OnScopeExit / Z; g_p = p; } // right: the scope exit, two ways
void n17() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMib::g_OnScopeExitWithException / Z; g_p = p; } // right: the one with an exception, direct
void n18() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMib::g_OnScopeExitWithException / Z; g_p = p; } // right: the one with an exception, two ways
