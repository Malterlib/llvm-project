// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: engine}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=RAN
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-actor-phase.DebugExclusions: engine}}" %s -- -std=c++23 -I %S/Inputs -DA23_PLAIN 2>/dev/null | FileCheck %s --check-prefix=SKIPPED

// Assignment 23 item 3 (CONTRACTS.md §2.5.0 after the tenth audit, E3): the new engine runs for a translation unit
// whether or not it has a function to verify; its naming rule reports these formations (the tenth audit's
// var/f04.cpp). The debug mode `engine` says whether the engine ran for the rule, without forcing it: here it ran;
// without the annotation it didn't (the shortcut).
// RAN: exclusion-engine ran
// SKIPPED: exclusion-engine not run: the translation unit declares nothing this rule verifies
#ifdef A23_PLAIN
void fg_Need(char const *_p);
#else
void fg_Need([[clang::annotate("malterlib-static-storage")]] char const *_p);
#endif
template <void (*F)(char const *)> struct TF {};
using A = TF<&fg_Need>;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage{{.*}}
TF<fg_Need> *g_ptr;
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage{{.*}}
static_assert(&fg_Need != nullptr);
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage{{.*}}
void fg_X(TF<&fg_Need> *);
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage{{.*}}
