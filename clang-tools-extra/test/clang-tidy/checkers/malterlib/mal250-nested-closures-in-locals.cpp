// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/run-with-time-limit.py 20 clang-tidy %s '-checks=-*,malterlib-actor-phase' "-config={CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs -Wno-everything | count 0
// RUN: %python %S/Inputs/run-with-time-limit.py 20 clang-tidy %s '-checks=-*,malterlib-actor-phase' "-config={CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -std=c++23 -I %S/Inputs -Wno-everything | count 0

// Closures each held in a local of the next, 24 deep: the initializer of a local is gone through once, not twice for each level.
int fg_Leaf();
#define W(...) [] { auto f = __VA_ARGS__; return f(); }
#define W4(...) W(W(W(W(__VA_ARGS__))))
#define W20(...) W4(W4(W4(W4(W4(__VA_ARGS__)))))
int fg_Nested() { auto fOuter = W20(W4([] { return fg_Leaf(); })); return fOuter(); }
