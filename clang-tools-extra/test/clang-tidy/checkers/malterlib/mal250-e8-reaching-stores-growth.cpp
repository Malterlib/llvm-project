// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/reaching-stores.py stores 9600 > %t.stores.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.stores.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s -check-prefix=STORES
// RUN: %python %S/Inputs/reaching-stores.py bad 9600 > %t.bad.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.bad.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s -check-prefix=BAD
// RUN: %python %S/Inputs/reaching-stores.py chain 1600 > %t.chain.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 30 clang-tidy %t.chain.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s -check-prefix=CHAIN
// RUN: %python %S/Inputs/reaching-stores.py arrays 4800 > %t.arrays.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.arrays.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs" 2>&1 | FileCheck %s -check-prefix=ARRAYS

// What a load of a local gives by the stores that reach it (DEFINITION-2 2.1.2) is decided once per store, not per load: the
// walk back from every load took 12 seconds for 3,200 conditional stores and reads in a loop, growing with more than the
// square (these runs ended in minutes); now it takes no longer than without it. The reports are printed only when the run
// finishes (a run the wall-time limit stops fails the test).
// STORES-NOT: warning:
// STORES: :9605:{{[0-9]+}}: warning: '_p' is declared to point to what has static storage duration
// STORES-NOT: warning:
// BAD-COUNT-9601: warning: '_p' is declared to point to what has static storage duration
// CHAIN-NOT: warning:
// CHAIN: warning: '_p' is declared to point to what has static storage duration
// CHAIN-NOT: warning:
// (Arrays of pointers declared DMibStaticStorage, R110: each local array and each pointer to an element is decided once.)
// ARRAYS-NOT: warning:
// ARRAYS: warning: '_a' is declared to point to what has static storage duration
// ARRAYS-NOT: warning:
