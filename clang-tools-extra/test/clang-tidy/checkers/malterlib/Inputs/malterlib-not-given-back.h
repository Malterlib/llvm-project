#pragma once

// DMibNotGivenBack (CONTRACTS.md §2.3 "Usability on real actors"; the design reviews/design-keyed-entries P1c): on a
// parameter, the function's result, by pointer, reference, view, iterator or handle, is never that argument, a part of
// it, nor what is reached through it; and the function stores none of those where it can be read after the call.
// Verified in the annotated function's own body (malterlib-actor-phase, the new engine): at each return, and at each
// write into anything but a local or temporary whose address is never taken.
#define DMibNotGivenBack [[clang::annotate("malterlib-not-given-back")]]
