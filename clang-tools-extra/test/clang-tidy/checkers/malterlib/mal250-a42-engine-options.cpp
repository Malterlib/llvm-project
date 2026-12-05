// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: New}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-ENGINE %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.NewEngineRules: 'DMibKeepsGivenFunction;DMibKeepGivenFunction'}}" --checks='-*,malterlib-coroutine-lambda-call' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-RULES %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: both, malterlib-actor-phase.NewEngineRules: 'DMibReturnsThreadLocal;const'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=CHECK-VALID %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: both}}" --checks='-*,malterlib-thread-local-storage' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-NO-OLD %s

// Assignment 42, fix list 13 item 2: the engine options of the checks the new engine verifies for. An `Engine` that
// isn't `old`, `new` or `both` (here `New`) and a name in `NewEngineRules` that is no rule's annotation (here a
// misspelling) are reported as invalid configuration values, as clang-tidy reports one of its own options; valid
// values are not. `old` or `both` on a check none of whose rules has an old engine any more (list D's was removed) is
// invalid too: the check runs its default.
// CHECK-NO-OLD: warning: invalid configuration value 'both' for option 'malterlib-thread-local-storage.Engine'; the rules of this check have no old engine: expected 'new' [clang-tidy-config]
// CHECK-ENGINE: warning: invalid configuration value 'New' for option 'malterlib-actor-phase.Engine'; expected 'old', 'new' or 'both' [clang-tidy-config]
// CHECK-RULES: warning: invalid configuration value 'DMibKeepGivenFunction' in option 'malterlib-coroutine-lambda-call.NewEngineRules'; expected the annotations of the new engine's rules {{.*}} [clang-tidy-config]
int g_I;
// CHECK-VALID-NOT: invalid configuration
