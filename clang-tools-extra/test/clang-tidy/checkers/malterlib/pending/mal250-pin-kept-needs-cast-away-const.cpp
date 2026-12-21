// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 2>&1 | FileCheck --check-prefix=ALONE %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" --checks='-*,malterlib-actor-phase,malterlib-cast-away-const' %s -- -std=c++23 2>&1 | FileCheck --check-prefix=ALONE %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" --checks='-*,malterlib-actor-phase,malterlib-cast-away-const' %s -- -std=c++23 2>&1 | FileCheck --allow-empty --implicit-check-not='error:' --check-prefix=NONE %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 2>&1 | FileCheck --allow-empty --implicit-check-not='error:' --check-prefix=NONE %s

// [7.1.3] KeptConstParameters requires malterlib-cast-away-const, enabled by its own option too: without it nothing reports that a
// callee writes through a view to const. A configuration error, once per unit (R30). With both, and with the option off, none.
// ALONE: error: {{.*}}KeptConstParameters{{.*}}malterlib-cast-away-const{{.*}} [clang-tidy-config]
// ALONE-NOT: error:
// NONE-NOT: error:
int g_I;
int g_J;
