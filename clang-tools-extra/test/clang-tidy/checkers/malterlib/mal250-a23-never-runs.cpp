// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null > %t.implicit1.txt && FileCheck --input-file=%t.implicit1.txt %s --implicit-check-not="NOT JUSTIFIED" --implicit-check-not=exclusion-unaccounted && not grep -E 'NOT JUSTIFIED' %t.implicit1.txt && not grep -E 'exclusion-unaccounted' %t.implicit1.txt

// Assignment 23 items 1, 2 and 4 (CONTRACTS.md §2.5.0 after the tenth audit): code that never runs is recorded with
// its reason, and every function definition clang has is a root, a refused root or a recorded exclusion.
// E1: a generic lambda never instantiated (its pattern, "a templated pattern never instantiated"; the refusal walk no
// longer calls its body "a root of its own"); one that is called is a root, and its bug reported.
// E2: the argument of a builtin that doesn't evaluate it ("an unevaluated operand"; an in-place lambda in it isn't
// "called in place"); `__builtin_dynamic_object_size` evaluates its argument, and the bug in it is reported.
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
void fg_Need(DMibStaticStorage TV _p);

void k01() { auto l = []<class T>() { char L = 0; fg_Need(&L); }; (void)l; }
// CHECK-DAG: exclusion-at root finder {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:23 a templated pattern never instantiated
// CHECK-DAG: exclusion-at refusal walk {{.*}}mal250-a23-never-runs.cpp:[[@LINE-2]]:23 a templated pattern never instantiated
auto g_l02 = [](auto) { char L = 0; fg_Need(&L); };
// CHECK-DAG: exclusion-at root finder {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:14 a templated pattern never instantiated
void k03() { auto l = [](auto) { char L = 0; fg_Need(&L); }; l(1); }
// CHECK-DAG: mal250-a23-never-runs.cpp:[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage
// CHECK-DAG: exclusion-at root finder {{.*}}mal250-a23-never-runs.cpp:[[@LINE-2]]:23 a templated pattern{{$}}

void n01() { char L = 0; (void)__builtin_constant_p(([&] { g_p = &L; }(), 1)); }
// CHECK-DAG: exclusion-at refusal walk {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:32 an unevaluated operand
// CHECK-DAG: exclusion-at lowering {{.*}}mal250-a23-never-runs.cpp:[[@LINE-2]]:32 an unevaluated operand
// CHECK-DAG: exclusion-at root finder {{.*}}mal250-a23-never-runs.cpp:[[@LINE-3]]:54 an unevaluated operand
void n02() { char L = 0; (void)__builtin_object_size(([&] { g_p = &L; }(), &L), 0); }
// CHECK-DAG: exclusion-at refusal walk {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:32 an unevaluated operand
void n03() { char L = 0; (void)__builtin_dynamic_object_size(([&] { g_p = &L; }(), &L), 0); }
// CHECK-DAG: mal250-a23-never-runs.cpp:[[@LINE-1]]:75: warning: 'g_p' is declared to point to what has static storage
void n04() { char L = 0; (void)__builtin_classify_type(([&] { g_p = &L; }(), 1)); }
// CHECK-DAG: exclusion-at refusal walk {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:32 an unevaluated operand
void n05() { char L = 0; [[assume(([&] { g_p = &L; }(), true))]]; }
// CHECK-DAG: exclusion-at root finder {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:36 an unevaluated operand
void n06() { char L = 0; __builtin_assume(([&] { g_p = &L; }(), true)); }
// CHECK-DAG: exclusion-at refusal walk {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:26 an unevaluated operand
void n08() { char L = 0; (void)__builtin_constant_p(g_p = &L); }
// CHECK-DAG: exclusion-at lowering {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:32 an unevaluated operand
// A constant initializer: the compiler evaluates it, and the lambda called in place in it isn't lowered anywhere.
inline int g_c = [] { return 1; }();
// CHECK-DAG: exclusion-at root finder {{.*}}mal250-a23-never-runs.cpp:[[@LINE-1]]:18 a constant initializer
// CHECK-DAG: exclusion-at lowering {{.*}}mal250-a23-never-runs.cpp:[[@LINE-2]]:12 a constant initializer
// CHECK-DAG: exclusion-engine ran
// CHECK-DAG: exclusion-accounting definitions {{[0-9]+}} unaccounted 0
