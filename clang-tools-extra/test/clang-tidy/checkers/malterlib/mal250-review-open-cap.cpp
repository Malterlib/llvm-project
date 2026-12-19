// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/solver-open-cap.py 64 > %t.64.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.64.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --check-prefix=CAP64 --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/solver-open-cap.py 65 > %t.65.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.65.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --check-prefix=CAP65 --implicit-check-not="{{warning|error}}:"
// RUN: %python %S/Inputs/solver-open-cap.py 200 > %t.200.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.200.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s --check-prefix=CAP200 --implicit-check-not="{{warning|error}}:"

// The target cap of the solver (64 places, SOLVER.md §4) on an OPEN cell: a local whose address is taken, given more
// distinct string literals than the cap in code that also reads it. The cap cut the cell's places to `unknown`; the
// next store of one of them added it back, a change that took the blocks that load the cell again, which stored it
// again: the solve never ended (65 literals and more, in a loop, in straight-line code, and into a member of an aggregate with a default member
// initializer; under the wall-time limit the run
// stops without its reports). Once the cap cut a cell's places, what is stored into it is cut the same way, so its
// contents only grow. Each function's report is printed only when the run finishes: the literals are static, but an
// OPEN cell also holds what can't be told.

// CAP64: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CAP64: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CAP64: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CAP65: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CAP65: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CAP65: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CAP200: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CAP200: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CAP200: warning: 'g_pName' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
