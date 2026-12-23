// RUN: %python %S/Inputs/closures-growth.py nest 24 > %t.nest.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.nest.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/closures-growth.py twice 40 > %t.twice.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.twice.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/closures-growth.py cycle 30 > %t.cycle.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.cycle.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/closures-growth.py loops 128 > %t.loops.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.loops.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"

// The cost of closures in place: each body is lowered at each of its runs, within a budget of what the closures of the function add to
// it; the walks around them go through each statement once, and what a pointer can hold at a place is searched for once. (Before, 24
// closures nested took 40 s, the time of closures each calling the one before twice doubled with each, and 30 pointers in a cycle took
// 26 times what they take without the closure; the places of a run stayed in the state after it, which every later loop joined: the
// cube of the number of runs.)

// CHECK: warning: 'L' ends with its scope, but {{.*}}
