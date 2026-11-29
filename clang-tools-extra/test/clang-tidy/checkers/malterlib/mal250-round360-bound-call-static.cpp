// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 360, keeps-function finding 1, list B: a bound call assigned is kept,
// so a prvalue it holds a reference to proves nothing (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CRunner2 : CActor { TCFuture<int> f_S(DMibStaticStorage int const *_p); };
static int const g_X = 1;
using CBound = NMib::NConcurrency::TCBoundActorCall<int, false>;
inline CBound g_Bound;
TCFuture<int> fg_Temp(TCActor<CRunner2> A) { co_return co_await A(&CRunner2::f_S, &g_X); } // C: awaited
void fg_Init(TCActor<CRunner2> A) { auto B = A(&CRunner2::f_S, &g_X); g_Bound = fg_Move(B); } // W control: kept, given a prvalue
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
void fg_Assign(TCActor<CRunner2> A) { g_Bound = A(&CRunner2::f_S, &g_X); } // W (not reported by c394e821a4bb): kept by the assignment
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
TCFuture<int> fg_Called(TCActor<CRunner2> A) { return A(&CRunner2::f_S, &g_X).f_Call(); } // C: f_Call of its own
