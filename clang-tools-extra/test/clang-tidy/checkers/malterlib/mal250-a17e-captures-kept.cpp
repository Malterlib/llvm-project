// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17e, item 4: a by-reference capture of the annotated declaration itself is followed only while the
// closure can only run during a call it is given to (called, or given to a callee that can't keep it); returned,
// stored, given to an asynchronous callee or to one declared to keep it, it leaves there. A callee that keeps what
// it is given without saying so (fg_StoreIt) is its own contract's business.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
// A by-reference capture of the annotated declaration itself is followed only while the closure can only run during a
// call it is given to: where it is called, or given to a callee that can't keep it. Anywhere else it leaves.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
template <typename F> void fg_Call(F &&_f) { _f(); }
template <typename F> void fg_CallConst(F const &_f) { _f(); }
template <typename F> TCFuture<int> fg_Later(F &&_f) { (void)_f; co_return 0; }
template <typename F> DMibKeepsGivenFunction void fg_KeepIt(F &&_f) { (void)_f; }
NMib::NFunction::TCFunction<void ()> g_fStored;
template <typename F> void fg_StoreIt(F &&_f) { g_fStored = NMib::NFunction::TCFunction<void ()>(_f); }
auto fg_Returned(DMibStaticStorage int const *_p) { return [&] { fg_Need(_p); }; } // W returned: _p is gone when it runs
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
struct CMember
{
	NMib::NFunction::TCFunction<void ()> m_f;
	void f_Set(DMibStaticStorage int const *_p) { m_f = [&] { fg_Need(_p); }; } // W stored in a member
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
};
void fg_Global(DMibStaticStorage int const *_p) { g_fStored = [&] { fg_Need(_p); }; } // W stored in a global
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void fg_Async(DMibStaticStorage int const *_p) { (void)fg_Later([&] { fg_Need(_p); }); } // W given to an asynchronous callee
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void fg_Kept(DMibStaticStorage int const *_p) { fg_KeepIt([&] { fg_Need(_p); }); } // W given to one declared to keep it
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void fg_Called(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; l(); } // W (17f: a closure that leaves is reported where it is made, with what it captures by reference) called
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void fg_Given(DMibStaticStorage int const *_p) { fg_Call([&] { fg_Need(_p); }); } // W (17f: a closure that leaves is reported where it is made, with what it captures by reference) given to an ordinary callee
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void fg_GivenConst(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; fg_CallConst(l); } // W (17f: a closure that leaves is reported where it is made, with what it captures by reference)
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void fg_GivenStored(DMibStaticStorage int const *_p) { fg_StoreIt([&] { fg_Need(_p); }); } // W (17f: a closure that leaves is reported where it is made, with what it captures by reference) the callee keeps it: its own contract's business
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void fg_Coroutine(DMibStaticStorage int const *_p) { (void)[&]() -> TCFuture<int> { fg_Need(_p); co_return 0; }(); } // W an asynchronous call operator
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
