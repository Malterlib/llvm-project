#pragma once

// DMibRunsGivenFunctionInPlace (CONTRACTS.md §2.3 "Usability on real actors"; the design reviews/design-keyed-entries
// P3, there named DMibCallsBeforeReturn): on a callable parameter, the function calls the callable it is given only
// before it returns, and keeps no copy of it. Verified in the annotated function's own body
// (malterlib-coroutine-lambda-call, the new engine): its value, as it is or through a recognised move or forward, may
// only be called, or given to a parameter declared the same. A closure written at such a call is judged by the entries
// rule as a lambda called in place there.
#define DMibRunsGivenFunctionInPlace [[clang::annotate("malterlib-runs-given-function-in-place")]]
