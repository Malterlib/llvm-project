// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: off}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-OFF,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-UNION,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: both}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-BOTH,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: ungated}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-REMOVED,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: reasons}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-REMOVED,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: names}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-REMOVED,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: names-nolists}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-REMOVED,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: local}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-REMOVED,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: local-nolists}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-REMOVED,CHECK-RUNS %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-NONE,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: rows}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-ROWS,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: Off}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-CASE,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.PhaseWorkBudget: 1000}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-WORK,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.PhasePlaceBudget: 1000}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-PLACE,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugBodilessHolders: any}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-BODILESS,CHECK-RUNS %s
// RUN: not clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/mal250-a87-debug-key.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefix=CHECK-FILE %s

// malterlib-actor-phase's debug option DebugPhaseRows takes `on` (the default) and `dump` (also each root's lowering
// printed): the values of the collection rule's earlier implementations (`off`, `union`, `both`, `ungated`, `reasons`,
// `names`, `names-nolists`, `local`, `local-nolists`) are told as removed, any other value (also one of another case) as
// none of them, once, as a configuration error, and the check runs as it does without it (as `on`). In the options file
// the debugging options are options no check reads there.
// CHECK-OFF: error: the value 'off' of the option 'malterlib-actor-phase.DebugPhaseRows' was removed with the earlier implementations of the collection rule: the local rule is its only implementation; remove the value from the configuration [clang-tidy-config]
// CHECK-UNION: error: the value 'union' of the option 'malterlib-actor-phase.DebugPhaseRows' was removed {{.*}} [clang-tidy-config]
// CHECK-BOTH: error: the value 'both' of the option 'malterlib-actor-phase.DebugPhaseRows' was removed {{.*}} [clang-tidy-config]
// CHECK-REMOVED: error: the value '{{[a-z-]+}}' of the option 'malterlib-actor-phase.DebugPhaseRows' was removed {{.*}} [clang-tidy-config]
// CHECK-NONE-NOT: was removed
// CHECK-ROWS: error: the value 'rows' of the option 'malterlib-actor-phase.DebugPhaseRows' is none of on, dump; the check runs as with on [clang-tidy-config]
// CHECK-CASE: error: the value 'Off' of the option 'malterlib-actor-phase.DebugPhaseRows' is none of on, dump{{.*}}
// The budget and debug options of the earlier implementation are removed too.
// CHECK-WORK: error: the option 'malterlib-actor-phase.PhaseWorkBudget' was removed with the collection rule's earlier implementation, which read it; the rule checks each function body locally, with no budget; remove the option from the configuration [clang-tidy-config]
// CHECK-PLACE: error: the option 'malterlib-actor-phase.PhasePlaceBudget' was removed {{.*}} [clang-tidy-config]
// CHECK-BODILESS: error: the option 'malterlib-actor-phase.DebugBodilessHolders' was removed {{.*}} [clang-tidy-config]
// CHECK-FILE: the option 'DebugPhaseRows' in '{{.*}}mal250-a87-debug-key.yaml' (line 2) is unknown: no check reads it
// CHECK-RUNS: :[[@LINE+7]]:19: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_Clear() { mp_Items.f_Clear(); } // W
};
