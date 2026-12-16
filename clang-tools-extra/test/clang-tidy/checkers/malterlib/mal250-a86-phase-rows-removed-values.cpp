// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: off}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-OFF,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-UNION,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: both}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-BOTH,CHECK-RUNS %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-NONE,CHECK-RUNS %s

// Assignment 86 item 4: the values `off`, `union` and `both` of malterlib-actor-phase's debug option DebugPhaseRows
// ran the older walk of the collection rule, deleted; a configuration that still sets one is told so, once, as a
// configuration error, and the check runs as it does without it (the phase rows alone, as `on`, the default).
// CHECK-OFF: error: the value 'off' of the option 'malterlib-actor-phase.DebugPhaseRows' was removed with the older implementation of the collection rule: the phase rows are its only implementation; remove the value from the configuration [clang-tidy-config]
// CHECK-UNION: error: the value 'union' of the option 'malterlib-actor-phase.DebugPhaseRows' was removed {{.*}} [clang-tidy-config]
// CHECK-BOTH: error: the value 'both' of the option 'malterlib-actor-phase.DebugPhaseRows' was removed {{.*}} [clang-tidy-config]
// CHECK-NONE-NOT: was removed
// CHECK-RUNS: :[[@LINE+8]]:19: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_Clear'; change it in a function of that phase (DMibActorPhase) [malterlib-actor-phase]
// CHECK-RUNS-NOT: phase rows:
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_Clear() { mp_Items.f_Clear(); } // W
};
