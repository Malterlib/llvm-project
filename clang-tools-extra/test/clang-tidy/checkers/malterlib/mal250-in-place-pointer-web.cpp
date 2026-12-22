// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/in-place-pointer-web.py 12 > %t.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 20 clang-tidy %t.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}\" -- -std=c++20 -I %S/Inputs; echo status \$?" 2>&1 | FileCheck %s --implicit-check-not="warning:"

// 12 pointers, each assigned from every other one, read in a closure in place:
// the bindings ask each value once, so what the closure names is told, in time.

// CHECK: warning: 'mp_M' is declared to lose entries only in Destroy
// CHECK: warning: 'L' ends with its scope
// CHECK: status 0
