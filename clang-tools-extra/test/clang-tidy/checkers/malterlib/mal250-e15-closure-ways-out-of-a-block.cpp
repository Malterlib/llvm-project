// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// What a closure gives a local on each way through it, where an exception can leave a block before its end: the handler is
// reached with what the local held before. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; TCFuture<int> fg_Work(); void fg_May(); thread_local int t_Value; int g_Value; extern bool g_b;
TCFuture<int> a01() { int *p = &t_Value; auto l = [&] { try { fg_May(); p = &g_Value; } catch (...) { } }; l(); co_await fg_Work(); co_return *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> a02() { int *p = &t_Value; [&] { try { fg_May(); p = &g_Value; } catch (...) { } }(); co_await fg_Work(); co_return *p; } // W in place
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> a03() { int *p = &t_Value; auto k = [&] { try { fg_May(); p = &g_Value; } catch (...) { } }; auto l = [&] { k(); }; l(); co_await fg_Work(); co_return *p; } // W two deep
// CHECK-MESSAGES: :[[@LINE-1]]:167: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> a04() { int *p = &t_Value; try { fg_May(); p = &g_Value; } catch (...) { } co_await fg_Work(); co_return *p; } // W without a closure
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> a05() { int *p = &t_Value; auto l = [&] { try { fg_May(); if (g_b) fg_May(); p = &g_Value; } catch (...) { } }; l(); co_await fg_Work(); co_return *p; } // W two blocks
// CHECK-MESSAGES: :[[@LINE-1]]:163: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> a06() { int *p = &t_Value; auto l = [&] { if (g_b) p = &g_Value; }; l(); co_await fg_Work(); co_return *p; } // W an if, no try
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> a07() { int *p = &t_Value; auto l = [&] { p = &g_Value; }; l(); co_await fg_Work(); co_return *p; } // C given each time
TCFuture<int> a08() { int *p = &t_Value; auto l = [&] { try { fg_May(); p = nullptr; } catch (...) { } }; l(); co_await fg_Work(); co_return p ? *p : 0; } // W null
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> a09() { int *p = &t_Value; p = &g_Value; co_await fg_Work(); co_return *p; } // C given each time, without a closure
TCFuture<int> b01() { int *p = &t_Value; auto l = [&] { try { p = &t_Value; fg_May(); p = &g_Value; } catch (...) { } }; p = &g_Value; l(); co_await fg_Work(); co_return *p; } // W what was stored before it threw
// CHECK-MESSAGES: :[[@LINE-1]]:172: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> b02() { int *p = &t_Value; auto l = [&] { try { fg_May(); p = &g_Value; } catch (...) { p = &g_Value; } }; l(); co_await fg_Work(); co_return *p; } // C the handler gives it too
TCFuture<int> b03() { int *p = &t_Value; auto l = [&] { fg_May(); p = &g_Value; }; l(); co_await fg_Work(); co_return *p; } // C an exception leaves the function too
TCFuture<int> b04() { int *p = &t_Value; auto l = [&] { try { fg_May(); p = &g_Value; } catch (int) { } }; l(); co_await fg_Work(); co_return *p; } // W one type caught
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> b05() { int *p = &t_Value; auto l = [&] { try { try { fg_May(); p = &g_Value; } catch (int) { throw; } } catch (...) { } }; l(); co_await fg_Work(); co_return *p; } // W thrown on
// CHECK-MESSAGES: :[[@LINE-1]]:175: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> b06() { int *p = &t_Value; struct CGuard { ~CGuard() noexcept(false); }; auto l = [&] { try { { CGuard g; } p = &g_Value; } catch (...) { } }; l(); co_await fg_Work(); co_return *p; } // W a destructor that can throw
// CHECK-MESSAGES: :[[@LINE-1]]:194: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> b07() { int *p = &t_Value; auto l = [&]() -> TCFuture<int> { try { co_await fg_Work(); p = &g_Value; } catch (...) { } co_return 0; }; co_await l(); co_await fg_Work(); co_return *p; } // W a co_await that can throw
// CHECK-MESSAGES: :[[@LINE-1]]:195: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> b08() { int *p = &t_Value; { auto g = g_OnScopeExit / [&] { p = &t_Value; }; try { fg_May(); g.f_Clear(); } catch (...) { } p = &g_Value; } co_await fg_Work(); co_return *p; } // W a guard cancelled only when nothing threw
// CHECK-MESSAGES: :[[@LINE-1]]:186: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> b09() { int *p = &t_Value; { auto g = g_OnScopeExit / [&] { p = &t_Value; }; p = &g_Value; fg_May(); g.f_Clear(); } co_await fg_Work(); co_return *p; } // W a guard cancelled on each way: not told
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: 'p' refers to thread-local data of the thread that ran before the suspension{{.*}}
TCFuture<int> b10() { int *p = &t_Value; { auto g = g_OnScopeExit / [&] { p = &t_Value; }; p = &g_Value; try { g.f_Clear(); } catch (...) { } } co_await fg_Work(); co_return *p; } // C nothing before the cancel can throw
