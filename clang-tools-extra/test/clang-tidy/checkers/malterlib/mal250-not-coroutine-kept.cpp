// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Where a closure's own copy is kept beyond the closure, and the closure is given to a function that gives a future (R355 (c)): declared
// DMibNotCoroutine, the closure runs in place and the store is reported; not declared so, what the parameter is declared isn't credited,
// which is reported at the declaration instead of the store: the report moves, and is back at the store once the function is declared.
// W: reported there, C: not.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
struct CHandle { CHandle(int); CHandle(CHandle const &); ~CHandle(); int *m_p; };
void fg_Check(CHandle const &_Handle);
struct CFunction { CFunction(); template <typename F> CFunction &operator = (DMibKeepsArgument F &&_f) { m_p = new auto(_f); return *this; } ~CFunction(); void *m_p; };
inline CFunction g_fKept;
struct CNot { template <typename F> DMibNotCoroutine TCFuture<int> operator / (DMibRunsGivenFunctionInPlace F &&_f) const; }; // C
template <typename F> TCFuture<int> CNot::operator / (F &&_f) const { _f(); return {}; }
struct CMay { template <typename F> TCFuture<int> operator / (DMibRunsGivenFunctionInPlace F &&_f) const; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_f' is declared DMibRunsGivenFunctionInPlace, but what 'operator/' returns is a type with a promise, so by its declaration it may be a corou{{.*}}
template <typename F> TCFuture<int> CMay::operator / (F &&_f) const { _f(); return {}; }
TCFuture<int> fg_KeptNot() { CHandle h(1); co_await (CNot() / [q = h]() { g_fKept = [&] { fg_Check(q); }; return 1; }); co_return 0; } // W the closure's own copy is kept
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'q' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); ke{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: the closure's own copy of 'q' ends with the closure, but what refers to it is kept here (stored where it can be read after that, or captured {{.*}}
TCFuture<int> fg_KeptMay() { CHandle h(1); co_await (CMay() / [q = h]() { g_fKept = [&] { fg_Check(q); }; return 1; }); co_return 0; } // C reported where CMay's operator is declared
TCFuture<int> fg_UsedNot() { CHandle h(1); co_await (CNot() / [q = h]() { fg_Check(q); return 1; }); co_return 0; } // C
TCFuture<int> fg_UsedMay() { CHandle h(1); co_await (CMay() / [q = h]() { fg_Check(q); return 1; }); co_return 0; } // C
