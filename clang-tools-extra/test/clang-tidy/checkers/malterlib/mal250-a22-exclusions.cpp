// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -I %S/Inputs -isystem %S/Inputs/mal250-system 2>/dev/null > %t.implicit1.txt && FileCheck --input-file=%t.implicit1.txt %s --implicit-check-not="NOT JUSTIFIED" && not grep -E 'NOT JUSTIFIED' %t.implicit1.txt

// Assignment 22 item 5 (CONTRACTS.md §2.5.0 after the ninth audit, NO SILENT EXCLUSION; LOWERING.md §14): the new
// engine's debug mode lists what it leaves out, by layer and reason, each reason on the closed list the language
// justifies. A reason outside it (NOT JUSTIFIED) fails the test.
#include "malterlib-actor-phase.h"

typedef char const *TV;
#include <mal250-a22-system.h>
DMibStaticStorage TV g_p = nullptr;

template <class T> int fg_Pattern(T _t) { return sizeof(_t); }
int g_Used = fg_Pattern(1);

consteval int fg_Immediate() { return 1; }

int fg_Branches() {
  if constexpr (sizeof(int) == 4)
    return [] { return 1; }();
  else
    return 2;
}

int fg_Unevaluated() { return noexcept(fg_Branches()) ? 1 : 0; }

void fg_Assembly(int &_r) { asm("" : "+r"(_r)); }

auto g_Leaves = [] { return 1; };
void fg_Run() { (void)g_Leaves(); }

int fg_Consteval() {
  if consteval {
    return fg_Immediate();
  } else {
    return 0;
  }
}

// CHECK-DAG: exclusion lowering 1 an expression lowered to unknown: justified
// CHECK-DAG: exclusion naming {{[0-9]+}} a templated pattern: justified
// CHECK-DAG: exclusion naming {{[0-9]+}} an unevaluated operand: justified
// CHECK-DAG: exclusion naming 1 a discarded branch: justified
// CHECK-DAG: exclusion refusal walk 1 a discarded branch: justified
// CHECK-DAG: exclusion refusal walk 1 the compile-time branch of if consteval: justified
// CHECK-DAG: exclusion refusal walk {{[0-9]+}} an unevaluated operand: justified
// CHECK-DAG: exclusion root finder {{[0-9]+}} a lambda called in place: justified
// CHECK-DAG: exclusion root finder 1 an immediate function: justified
// CHECK-DAG: exclusion root finder {{[0-9]+}} a templated pattern: justified
// CHECK-DAG: exclusion selection {{[0-9]+}} code in a system header: justified
// CHECK-DAG: exclusion-at lowering {{.*}}mal250-a22-exclusions.cpp:26:29 an expression lowered to unknown
// CHECK-DAG: exclusion-at root finder {{.*}}mal250-a22-exclusions.cpp:15:15 an immediate function
// CHECK-DAG: exclusion-at refusal walk {{.*}}mal250-a22-exclusions.cpp:18:3 a discarded branch
// CHECK-DAG: exclusion-at refusal walk {{.*}}mal250-a22-exclusions.cpp:32:3 the compile-time branch of if consteval
// CHECK-DAG: exclusion-at refusal walk {{.*}}mal250-a22-exclusions.cpp:28:17 a root of its own
// CHECK-DAG: exclusion-at root finder {{.*}}mal250-a22-exclusions.cpp:19:12 a lambda called in place
// CHECK-DAG: exclusion-refused 0
