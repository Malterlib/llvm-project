// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter,malterlib-coroutine-reference-capture,malterlib-coroutine-unsafe-this,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// A function that isn't listed MAY give back what it is given, by its type. That is only added to what else is known of the call:
// that it replaces the wrapper stays, as for its twin that gives nothing. Marks: // W wrong, // C correct, a line without one as it is reported.
#include "malterlib-concurrency.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; TCFuture<int> fg_Work(); TCFuture<int> fg_Suspend();
using FF = TCFunction<TCFuture<int> ()>; FF &fg_Replace(FF &_f); void fg_ReplaceV(FF &_f); FF &&fg_Pick(FF &_f); int &fg_Count(int &_n);
struct CAct : CActor { NMib::NContainer::TCMap<int, int> mp_Items; int mp_n = 0; TCActor<CAct> mp_Other;
	TCFuture<int> a01() { FF f = [this]() -> TCFuture<int> { co_await fg_Work(); co_return mp_n; }; co_return co_await fg_CallSafe(f); }
	TCFuture<int> a02() { FF f = []() -> TCFuture<int> { co_return 1; }; fg_ReplaceV(f); co_return co_await f(); }
	TCFuture<int> a03() { FF f = []() -> TCFuture<int> { co_return 1; }; fg_Replace(f); co_return co_await f(); }
	TCFuture<int> a04() { FF f = []() -> TCFuture<int> { co_return 1; }; auto *p = mp_Items.f_FindEqual(1); fg_ReplaceV(f); co_await f(); co_return *p; }
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> a05() { FF f = []() -> TCFuture<int> { co_return 1; }; auto *p = mp_Items.f_FindEqual(1); fg_Replace(f); co_await f(); co_return *p; }
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
};
TCFuture<int> b01() { int L = 0; FF f = []() -> TCFuture<int> { co_return 1; }; fg_ReplaceV(f); return f(); }
TCFuture<int> b02() { int L = 0; FF f = [&L]() -> TCFuture<int> { co_await fg_Work(); co_return L; }; fg_Replace(f); return fg_CallSafe(f); }
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a TCFuture coroutine lambda captures 'L' by reference but is not called directly wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:103: warning: the closure of a lambda coroutine that uses its captures after a suspension is given {{.*}}
TCFuture<int> b03() { FF f = [i = 1]() -> TCFuture<int> { co_await fg_Work(); co_return i; }; fg_ReplaceV(f); return f(); }
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: the closure of a lambda coroutine that uses its captures after a suspension is given {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:118: warning: a lambda coroutine that uses its captures after a suspension is called directly; the {{.*}}
TCFuture<int> b04() { FF f = [i = 1]() -> TCFuture<int> { co_await fg_Work(); co_return i; }; fg_Replace(f); return f(); }
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: the closure of a lambda coroutine that uses its captures after a suspension is given {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:117: warning: a lambda coroutine that uses its captures after a suspension is called directly; the {{.*}}