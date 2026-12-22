// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/closure-chain.py 900 > %t.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 20 clang-tidy %t.cpp '-checks=-*,malterlib-thread-local-storage' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -nostdinc++ -I %S/Inputs" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"

// 900 closures, each called twice by the next: the closure that a call is in is looked up once, not among all of them.
// What the first leaves by an exception reaches the handler through all of them.
// CHECK: warning: a pointer to thread-local data is stored in the variable 'g_p'
