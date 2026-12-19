// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/nested-awaits-every-check.py 26 > %t.cpp
// RUN: %python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.cpp '-checks=-*,malterlib-*' "-config={CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs -Wno-everything | FileCheck %s
// RUN: %python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.cpp '-checks=-*,malterlib-*' "-config={CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -std=c++23 -I %S/Inputs -Wno-everything | FileCheck %s

// Awaits nested 26 deep in each other's arguments, with every check, at the
// default options and with the options on: a walk of the checks goes
// through each statement once (childrenOnce, TCVisitOnce), never through an
// awaited operand both beside and inside its common expression, which made
// such a chain take time exponential in its depth (22 deep: 13 s; 26 deep:
// minutes). The time limit fails the run otherwise (a wall-time limit:
// `ulimit -t` doesn't stop clang-tidy, which handles SIGXCPU).

// CHECK: warning: parameter 'bad_name' should
