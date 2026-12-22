// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-async-destroy %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// What takes the guard of a cleanup, or what it reads, away is reported for every function of the name of a move, a swap or an
// exchange, also one of a project's own namespace that the options, which name `::NMib::fg_Move`, don't list. // W wrong, // C correct.
#include "malterlib-async-destroy.h"
using NReal::CTestActor; using NReal::fg_MakeActor;
namespace NX { template <typename T> T &&fg_Move(T &_V) { return static_cast<T &&>(_V); } template <typename T> void fg_Swap(T &_a, T &_b); template <typename T, typename U> T fg_Exchange(T &_a, U &&_b); }
template <typename T> void fg_Store(T &&_Destroy);
TCFuture<int> w01() { TCActor<CTestActor> A = fg_MakeActor(); TCActor<CTestActor> O = fg_MakeActor(); auto G = co_await NReal::fg_AsyncDestroy(A); NX::fg_Swap(A, O); co_return {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:148: warning: 'A', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is swapped here {{.*}}
TCFuture<int> w02() { TCActor<CTestActor> A = fg_MakeActor(); auto G = co_await NReal::fg_AsyncDestroy(A); auto Old = NX::fg_Exchange(A, fg_MakeActor()); co_return {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'A', which the guard of 'fg_AsyncDestroy' reads when the scope ends, is exchanged her{{.*}}
TCFuture<int> w03() { auto G = co_await NReal::fg_AsyncDestroy([]() -> TCFuture<int> { co_return 0; }); fg_Store(NX::fg_Move(G)); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: the result of 'fg_AsyncDestroy' is moved, so the cleanup can run after the locals it {{.*}}
TCFuture<int> w04() { auto G = co_await NReal::fg_AsyncDestroy([]() -> TCFuture<int> { co_return 0; }); auto O = NX::fg_Move(G); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: the result of 'fg_AsyncDestroy' is moved, so the cleanup can run after the locals it {{.*}}
TCFuture<int> c01() { auto G = co_await NReal::fg_AsyncDestroy([]() -> TCFuture<int> { co_return 0; }); co_return 0; } // C
