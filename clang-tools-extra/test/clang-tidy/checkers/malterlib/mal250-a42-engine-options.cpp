// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-ENGINE %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: old, malterlib-thread-local-storage.NewEngineRules: 'DMibReturnsThreadLocal'}}" --checks='-*,malterlib-thread-local-storage' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-BOTH %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.NewEngineRules: 'DMibKeepsGivenFunction'}}" --checks='-*,malterlib-coroutine-lambda-call' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-RULES %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase,malterlib-thread-local-storage,malterlib-coroutine-lambda-call' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=CHECK-NONE %s

// Assignment 54 item 3b: the options `Engine` and `NewEngineRules` of malterlib-actor-phase,
// malterlib-thread-local-storage and malterlib-coroutine-lambda-call chose between the annotation rules' two engines;
// they were removed with the old engine. A configuration that still sets one is told so, once per option, as a
// configuration error; the check runs as it does without it (mal250-a43-fl14-engine-options-default.cpp).
// CHECK-ENGINE: error: the option 'malterlib-actor-phase.Engine' was removed: the annotation rules have one engine, which verifies every rule; remove the option from the configuration [clang-tidy-config]
// CHECK-BOTH-DAG: error: the option 'malterlib-thread-local-storage.Engine' was removed: {{.*}} [clang-tidy-config]
// CHECK-BOTH-DAG: error: the option 'malterlib-thread-local-storage.NewEngineRules' was removed: {{.*}} [clang-tidy-config]
// CHECK-RULES: error: the option 'malterlib-coroutine-lambda-call.NewEngineRules' was removed: {{.*}} [clang-tidy-config]
int g_I;
// CHECK-NONE-NOT: was removed
