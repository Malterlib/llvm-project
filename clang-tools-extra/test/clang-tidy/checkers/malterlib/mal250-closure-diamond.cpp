// A closure that others call on more than one way, in a guard, given on, called and stored.
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
void Use(int);
template <typename F> DMibRunsGivenFunction int fg_Once(F &&_f) { _f(); return 0; }
void fg_Unknown(TCFunction<void ()> const &_f);
thread_local int t_V; TCFuture<int> fg_W(); extern int *g_p; extern TCFunction<void ()> g_f; bool B(); extern int g_V;

void fg_1() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; } g_p = p; } // wrong: diamond plain a guard, stored after
// CHECK: :[[@LINE-1]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_2() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } } // right: diamond plain a guard, stored before its end
void fg_3() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); if (B()) return; g_p = p; } } // right: diamond plain a guard, an early way out
// (A known false report.)
// CHECK: :[[@LINE-2]]:188: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_4() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } } // wrong: diamond plain a guard replaces it later
// CHECK: :[[@LINE-1]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_5() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); } } // right: diamond plain a guard uses it
void fg_6() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; fg_Unknown([&] { A1(); A2(); }); } // wrong: diamond plain given to unknown
// CHECK: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_7() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_f = [&] { A1(); A2(); }; } // wrong: diamond plain leaves
// CHECK: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_8() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; fg_Once([&] { A1(); A2(); }); g_p = p; } // wrong: diamond plain what runs it once
// CHECK: :[[@LINE-1]]:145: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_9() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; Z(); g_p = p; } // wrong: diamond plain called
// CHECK: :[[@LINE-1]]:150: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_10() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; g_p = p; Z(); } // right: diamond plain stored before the call
TCFuture<int> fg_11() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; } g_p = p; co_await fg_W(); co_return 0; } // wrong: diamond coroutine a guard, stored after
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:175: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_12() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } co_await fg_W(); co_return 0; } // right: diamond coroutine a guard, stored before its end
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_13() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; if (B()) co_return 1; g_p = p; } co_await fg_W(); co_return 0; } // right: diamond coroutine a guard, an early way out
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:195: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_14() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } co_await fg_W(); co_return 0; } // wrong: diamond coroutine a guard replaces it later
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:170: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_15() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); } co_await fg_W(); co_return 0; } // right: diamond coroutine a guard uses it
// (A known false report.)
// CHECK: :[[@LINE-2]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_16() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; fg_Unknown([&] { A1(); A2(); }); co_await fg_W(); co_return 0; } // wrong: diamond coroutine given to unknown
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_17() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_f = [&] { A1(); A2(); }; co_await fg_W(); co_return 0; } // wrong: diamond coroutine leaves
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_18() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; fg_Once([&] { A1(); A2(); }); g_p = p; co_await fg_W(); co_return 0; } // wrong: diamond coroutine what runs it once
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:155: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_19() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; Z(); g_p = p; co_await fg_W(); co_return 0; } // wrong: diamond coroutine called
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_20() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; g_p = p; Z(); co_await fg_W(); co_return 0; } // right: diamond coroutine stored before the call
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_21() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; Z(); co_await fg_W(); co_return 0; } // ? diamond coroutine called before the suspension
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_22() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; co_await fg_W(); Z(); co_return 0; } // wrong: diamond coroutine called after
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_23() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; co_await fg_W(); } co_return 0; } // wrong: diamond coroutine guard over the suspension
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_24() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; } g_p = p; } // wrong: wrapped diamond plain a guard, stored after
// CHECK: :[[@LINE-1]]:211: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_25() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } } // right: wrapped diamond plain a guard, stored before its end
// (A known false report.)
// CHECK: :[[@LINE-2]]:209: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_26() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); if (B()) return; g_p = p; } } // right: wrapped diamond plain a guard, an early way out
// (A known false report.)
// CHECK: :[[@LINE-2]]:234: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_27() { int *p = &t_V; TCFunction<void ()> X = [&] { p = &g_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } } // wrong: wrapped diamond plain a guard replaces it later
// CHECK: :[[@LINE-1]]:206: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_28() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); } } // right: wrapped diamond plain a guard uses it
void fg_29() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; fg_Unknown([&] { A1(); A2(); }); } // wrong: wrapped diamond plain given to unknown
// CHECK: :[[@LINE-1]]:56: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_30() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; g_f = [&] { A1(); A2(); }; } // wrong: wrapped diamond plain leaves
// CHECK: :[[@LINE-1]]:56: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_31() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; fg_Once([&] { A1(); A2(); }); g_p = p; } // wrong: wrapped diamond plain what runs it once
// CHECK: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_32() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; Z(); g_p = p; } // wrong: wrapped diamond plain called
// CHECK: :[[@LINE-1]]:196: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_33() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; g_p = p; Z(); } // right: wrapped diamond plain stored before the call
TCFuture<int> fg_34() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; } g_p = p; co_await fg_W(); co_return 0; } // wrong: wrapped diamond coroutine a guard, stored after
// CHECK: :[[@LINE-1]]:68: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:220: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_35() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } co_await fg_W(); co_return 0; } // right: wrapped diamond coroutine a guard, stored before its end
// (A known false report.)
// CHECK: :[[@LINE-2]]:68: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:218: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_36() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; if (B()) co_return 1; g_p = p; } co_await fg_W(); co_return 0; } // right: wrapped diamond coroutine a guard, an early way out
// (A known false report.)
// CHECK: :[[@LINE-2]]:68: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:240: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_37() { int *p = &t_V; TCFunction<void ()> X = [&] { p = &g_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } co_await fg_W(); co_return 0; } // wrong: wrapped diamond coroutine a guard replaces it later
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:215: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_38() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); } co_await fg_W(); co_return 0; } // right: wrapped diamond coroutine a guard uses it
// (A known false report.)
// CHECK: :[[@LINE-2]]:65: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_39() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; fg_Unknown([&] { A1(); A2(); }); co_await fg_W(); co_return 0; } // wrong: wrapped diamond coroutine given to unknown
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_40() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; g_f = [&] { A1(); A2(); }; co_await fg_W(); co_return 0; } // wrong: wrapped diamond coroutine leaves
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_41() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; fg_Once([&] { A1(); A2(); }); g_p = p; co_await fg_W(); co_return 0; } // wrong: wrapped diamond coroutine what runs it once
// CHECK: :[[@LINE-1]]:68: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:200: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_42() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; Z(); g_p = p; co_await fg_W(); co_return 0; } // wrong: wrapped diamond coroutine called
// CHECK: :[[@LINE-1]]:68: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:205: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_43() { int *p = nullptr; TCFunction<void ()> X = [&] { p = &t_V; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; g_p = p; Z(); co_await fg_W(); co_return 0; } // right: wrapped diamond coroutine stored before the call
// (A known false report.)
// CHECK: :[[@LINE-2]]:68: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_44() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; Z(); co_await fg_W(); co_return 0; } // ? wrapped diamond coroutine called before the suspension
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_45() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; co_await fg_W(); Z(); co_return 0; } // wrong: wrapped diamond coroutine called after
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_46() { int *p = &t_V; TCFunction<void ()> X = [&] { ++*p; }; TCFunction<void ()> A1 = [&] { X(); }; TCFunction<void ()> A2 = [&] { X(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; co_await fg_W(); } co_return 0; } // wrong: wrapped diamond coroutine guard over the suspension
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_47() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; } g_p = p; } // wrong: web plain a guard, stored after
// CHECK: :[[@LINE-1]]:261: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_48() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; g_p = p; } } // right: web plain a guard, stored before its end
void fg_49() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; Use(1); if (B()) return; g_p = p; } } // right: web plain a guard, an early way out
// (A known false report.)
// CHECK: :[[@LINE-2]]:284: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_50() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; g_p = p; } } // wrong: web plain a guard replaces it later
// CHECK: :[[@LINE-1]]:256: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_51() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; Use(1); } } // right: web plain a guard uses it
void fg_52() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; fg_Unknown([&] { A3(); A4(); }); } // wrong: web plain given to unknown
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_53() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; g_f = [&] { A3(); A4(); }; } // wrong: web plain leaves
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_54() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; fg_Once([&] { A3(); A4(); }); g_p = p; } // wrong: web plain what runs it once
// CHECK: :[[@LINE-1]]:241: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_55() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; auto Z = [&] { A3(); A4(); }; Z(); g_p = p; } // wrong: web plain called
// CHECK: :[[@LINE-1]]:246: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_56() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; auto Z = [&] { A3(); A4(); }; g_p = p; Z(); } // right: web plain stored before the call
TCFuture<int> fg_57() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; } g_p = p; co_await fg_W(); co_return 0; } // wrong: web coroutine a guard, stored after
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:270: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_58() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; g_p = p; } co_await fg_W(); co_return 0; } // right: web coroutine a guard, stored before its end
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_59() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; if (B()) co_return 1; g_p = p; } co_await fg_W(); co_return 0; } // right: web coroutine a guard, an early way out
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:290: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_60() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; g_p = p; } co_await fg_W(); co_return 0; } // wrong: web coroutine a guard replaces it later
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:265: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_61() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; Use(1); } co_await fg_W(); co_return 0; } // right: web coroutine a guard uses it
// (A known false report.)
// CHECK: :[[@LINE-2]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_62() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; fg_Unknown([&] { A3(); A4(); }); co_await fg_W(); co_return 0; } // wrong: web coroutine given to unknown
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_63() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; g_f = [&] { A3(); A4(); }; co_await fg_W(); co_return 0; } // wrong: web coroutine leaves
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_64() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; fg_Once([&] { A3(); A4(); }); g_p = p; co_await fg_W(); co_return 0; } // wrong: web coroutine what runs it once
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:250: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_65() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; auto Z = [&] { A3(); A4(); }; Z(); g_p = p; co_await fg_W(); co_return 0; } // wrong: web coroutine called
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:255: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_66() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; auto Z = [&] { A3(); A4(); }; g_p = p; Z(); co_await fg_W(); co_return 0; } // right: web coroutine stored before the call
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_67() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; auto Z = [&] { A3(); A4(); }; Z(); co_await fg_W(); co_return 0; } // ? web coroutine called before the suspension
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_68() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; auto Z = [&] { A3(); A4(); }; co_await fg_W(); Z(); co_return 0; } // wrong: web coroutine called after
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_69() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { if (B()) X(); }; auto A2 = [&] { if (B()) { X(); A1(); } }; auto A3 = [&] { A1(); A2(); X(); }; auto A4 = [&] { A3(); A2(); }; { auto G = g_OnScopeExit / [&] { A3(); A4(); }; co_await fg_W(); } co_return 0; } // wrong: web coroutine guard over the suspension
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_70() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; } g_p = p; } // wrong: one way plain a guard, stored after
// CHECK: :[[@LINE-1]]:167: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_71() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } } // right: one way plain a guard, stored before its end
void fg_72() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); if (B()) return; g_p = p; } } // right: one way plain a guard, an early way out
// (A known false report.)
// CHECK: :[[@LINE-2]]:190: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_73() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } } // wrong: one way plain a guard replaces it later
// CHECK: :[[@LINE-1]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_74() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); } } // right: one way plain a guard uses it
void fg_75() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; fg_Unknown([&] { A1(); A2(); }); } // wrong: one way plain given to unknown
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_76() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; g_f = [&] { A1(); A2(); }; } // wrong: one way plain leaves
// CHECK: :[[@LINE-1]]:41: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_77() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; fg_Once([&] { A1(); A2(); }); g_p = p; } // wrong: one way plain what runs it once
// CHECK: :[[@LINE-1]]:147: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_78() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; auto Z = [&] { A1(); A2(); }; Z(); g_p = p; } // wrong: one way plain called
// CHECK: :[[@LINE-1]]:152: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_79() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; auto Z = [&] { A1(); A2(); }; g_p = p; Z(); } // right: one way plain stored before the call
TCFuture<int> fg_80() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; } g_p = p; co_await fg_W(); co_return 0; } // wrong: one way coroutine a guard, stored after
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:176: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_81() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } co_await fg_W(); co_return 0; } // right: one way coroutine a guard, stored before its end
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_82() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; if (B()) co_return 1; g_p = p; } co_await fg_W(); co_return 0; } // right: one way coroutine a guard, an early way out
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-3]]:196: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_83() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } co_await fg_W(); co_return 0; } // wrong: one way coroutine a guard replaces it later
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:171: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_84() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; Use(1); } co_await fg_W(); co_return 0; } // right: one way coroutine a guard uses it
// (A known false report.)
// CHECK: :[[@LINE-2]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_85() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; fg_Unknown([&] { A1(); A2(); }); co_await fg_W(); co_return 0; } // wrong: one way coroutine given to unknown
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_86() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; g_f = [&] { A1(); A2(); }; co_await fg_W(); co_return 0; } // wrong: one way coroutine leaves
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_87() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; fg_Once([&] { A1(); A2(); }); g_p = p; co_await fg_W(); co_return 0; } // wrong: one way coroutine what runs it once
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_88() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; auto Z = [&] { A1(); A2(); }; Z(); g_p = p; co_await fg_W(); co_return 0; } // wrong: one way coroutine called
// CHECK: :[[@LINE-1]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p'
TCFuture<int> fg_89() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; auto Z = [&] { A1(); A2(); }; g_p = p; Z(); co_await fg_W(); co_return 0; } // right: one way coroutine stored before the call
// (A known false report.)
// CHECK: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_90() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; auto Z = [&] { A1(); A2(); }; Z(); co_await fg_W(); co_return 0; } // ? one way coroutine called before the suspension
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_91() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; auto Z = [&] { A1(); A2(); }; co_await fg_W(); Z(); co_return 0; } // wrong: one way coroutine called after
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
TCFuture<int> fg_92() { int *p = &t_V; auto X = [&] { ++*p; }; auto A1 = [&] { X(); }; auto A2 = [&] { A1(); }; { auto G = g_OnScopeExit / [&] { A1(); A2(); }; co_await fg_W(); } co_return 0; } // wrong: one way coroutine guard over the suspension
// CHECK: :[[@LINE-1]]:50: warning: a pointer to thread-local data is stored in the capture of 'p'
void fg_93() { int *p = nullptr; fg_Once([&, x = [&, q = (int *)nullptr] () mutable { if (q) g_p = q; q = &t_V; }] () mutable { auto a = [&x] { x(); }; auto b = [&x] { x(); }; auto c = [&a, &b] { a(); b(); }; fg_Once(c); }); } // wrong: a value kept between two calls through two closures
// CHECK: :[[@LINE-1]]:100: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_94() { int *p = nullptr; fg_Once([&, x = [&, q = (int *)nullptr] () mutable { if (q) g_p = q; q = &t_V; }] () mutable { auto a = [&x] { (void)&x; }; auto b = [&x] { (void)&x; }; auto c = [&a, &b] { a(); b(); }; fg_Once(c); }); } // ? a value kept between two calls through two closures
// CHECK: :[[@LINE-1]]:100: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_95() { int *p = nullptr; fg_Once([&, x = [&, q = (int *)nullptr] () mutable { if (q) g_p = q; q = &t_V; }] () mutable { auto a = [&x] {  }; auto b = [&x] {  }; auto c = [&a, &b] { a(); b(); }; fg_Once(c); }); } // ? a value kept between two calls through two closures
// CHECK: :[[@LINE-1]]:100: warning: a pointer to thread-local data is stored in the variable 'g_p'
