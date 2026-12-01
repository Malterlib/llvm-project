// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0: what a co_return gives leaves the frame; the promise's
// return_value takes it by reference, so what leaves is the value it
// designates, not the place holding it.
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
inline constexpr int gc_Value = 0;
TCFuture<int const *> fg_Give(DMibStaticStorage int const *_p) { co_await fg_Wait(); co_return _p; } // C the value, not the slot
DMibStaticStorage TCFuture<int const *> fg_GiveStatic(DMibStaticStorage int const *_p) { co_await fg_Wait(); co_return _p; } // C
TCFuture<int const **> fg_GiveSlot(DMibStaticStorage int const *_p) { co_await fg_Wait(); co_return &_p; } // W the slot
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
TCFuture<int const *const *> fg_GiveConstSlot(DMibStaticStorage int const *_p) { co_await fg_Wait(); co_return &_p; } // C a const view
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
