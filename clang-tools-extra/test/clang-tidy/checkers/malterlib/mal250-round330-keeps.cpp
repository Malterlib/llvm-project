// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 330, keeps finding 1 in list C: holdsCallable asks the instantiated
// class, with its bases (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
template <typename F> struct TCWrap : F {};
struct CRun { TCFuture<int> operator ()(); };
template <typename F, typename G> DMibKeepsGivenFunction TCFuture<int> fg_Two(F _f, TCWrap<G> _w); // W (not reported by c921b064707b) two parameters that can hold a callable
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'fg_Two<CRun, CRun>' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has 2 parameters that can hold a callable{{.*}}
DMibKeepsGivenFunction TCFuture<int> fg_One(TCWrap<CRun> _w); // C (reported by c921b064707b)
inline TCWrap<CRun> g_Wrap;
inline TCFuture<int> g_Two = fg_Two(CRun(), TCWrap<CRun>());
