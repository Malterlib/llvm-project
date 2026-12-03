// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --allow-empty --check-prefix=TL --implicit-check-not="warning:"
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: both}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=BOTH
// Fix list 2, item 1 (the gate runner's input, tools/remote/crash-static-member-out-of-class.cpp): the new engine crashed on it
// under both checks and every engine mode but old. Now: no crash; the one report of each mode is the address of a local.
// A static data member defined outside its class without an initializer, read
// as a constant (non-odr-use): the lowering evaluates the definition, which has
// no initializer (Linux: libstdc++'s __gnu_cxx::__numeric_traits_integer::__min, via <string>).
struct S { static const int m = 5; };
const int S::m;
thread_local int t_X;
[[clang::annotate("malterlib-returns-thread-local")]] int *fg_Get() { int n = S::m; (void)n; return &t_X; }
void fg_Keep([[clang::annotate("malterlib-static-storage")]] int const *_p);
void fg_Use() { int n = S::m; fg_Keep(&n); }
// BOTH: :[[@LINE-1]]:39: warning: '_p' is declared to point to what has static storage duration
// TL-NOT: warning:
