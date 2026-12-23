#pragma once

// DMibRunsGivenFunctionInPlace (CONTRACTS.md §2.3 "Usability on real actors"; the design reviews/design-keyed-entries
// P3, there named DMibCallsBeforeReturn): on a callable parameter, the function calls the callable it is given only
// before it returns, and keeps no copy of it. Verified in the annotated function's own body
// (malterlib-coroutine-lambda-call, the new engine): its value, as it is or through a recognised move or forward, may
// only be called, or given to a parameter declared the same. A closure written at such a call is judged by the entries
// rule as a lambda called in place there.
#define DMibRunsGivenFunctionInPlace [[clang::annotate("malterlib-runs-given-function-in-place")]]

// DMibGivenFunctionRunsArgumentInPlace: on a callable parameter, the callable given for it runs what IT is given in place
// (only before it returns, keeping no copy). Verified at each call against what is given; in the declaring function's body a
// closure given to that parameter is in place.
#define DMibGivenFunctionRunsArgumentInPlace [[clang::annotate("malterlib-given-function-runs-argument-in-place")]]

// DMibRunsHeldFunctionsInPlace: on a parameter that is a container of callables, the function runs what the container holds only
// before it returns, and keeps none of it. Verified in the function's body; a closure stored into a local container that is
// only given to parameters declared so is in place.
#define DMibRunsHeldFunctionsInPlace [[clang::annotate("malterlib-runs-held-functions-in-place")]]
