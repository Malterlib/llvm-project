// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/solver-register-map.py set 160 64 10 > %t.set.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 120 clang-tidy %t.set.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --check-prefix=SET --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/solver-register-map.py static 160 64 10 > %t.static.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 120 clang-tidy %t.static.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --check-prefix=STATIC --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/solver-register-map.py entries 160 64 10 > %t.entries.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 120 clang-tidy %t.entries.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --check-prefix=ENTRIES --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/solver-register-map.py part 160 64 10 > %t.part.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 120 clang-tidy %t.part.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --check-prefix=PART --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/solver-register-map.py tl 160 64 10 > %t.tl.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 120 clang-tidy %t.tl.cpp '-checks=-*,malterlib-thread-local-storage' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --check-prefix=TL --implicit-check-not="{{warning|error}}:"

// The solver drops the registers that aren't live where it carries a state
// along an edge (joinState). It erased them while iterating the register map,
// whose erase closes the gap by moving a later entry into it: the iteration
// then skipped entries and erased buckets that held none, so the map's count
// fell below its entries and wrapped below zero, and from then on every
// insertion doubled the map (the load test overflowed). Each function here
// (a chain of 64 `||` terms, 10 statements after it) took about two seconds
// and 560 MB on macOS before (all 160 more than five minutes; the real case,
// Malterlib7's CCodeStructure::fp_MatchAngleGroup, ran out of memory on
// Linux); the rule of each run makes the engine solve them: the members that
// never change, and each rule the checks run on the new engine by default.
// The last function breaks the rule: its report is printed only when the run
// finishes (a run the wall-time limit stops fails the test).

// SET: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspensions, but its const is cast away and it is changed here in 'f_Wrong' [malterlib-actor-phase]
// STATIC: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}} [malterlib-actor-phase]
// ENTRIES: warning: 'm_pEntry' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}} [malterlib-actor-phase]
// PART: warning: 'f_Wrong' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}} [malterlib-actor-phase]
// TL: warning: 'f_Wrong' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal), but what it returns here may not be{{.*}} [malterlib-thread-local-storage]
