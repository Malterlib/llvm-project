// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/aggregate-diamond.py 16 > %t.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 40 clang-tidy %t.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"

// The cells pass asks whether an object holds a trusted handle at any depth (holdsTrustedHandle) before it decides
// the object is too deep to be cells: the walk went into every member, so a class whose members repeat a class (a
// diamond 16 deep) took 2^16 walks of its leaves (56 s on Linux, 17 deep more than two minutes). Each class is walked
// once per question now. The report is printed only when the run finishes (under the wall-time limit).

// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
