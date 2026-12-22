// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/default-argument-chain.py 60 > %t.cpp
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 60 clang-tidy %t.cpp '-checks=-*,malterlib-thread-local-storage' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -nostdinc++ -I %S/Inputs" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"

// Default arguments that call functions with default arguments, 60 deep: whether each can throw is told once, not on each
// of the 2^59 paths to it. The first can throw, so the handler can read what stood before the store.
// CHECK: warning: a pointer to thread-local data is stored in the variable 'g_p'
