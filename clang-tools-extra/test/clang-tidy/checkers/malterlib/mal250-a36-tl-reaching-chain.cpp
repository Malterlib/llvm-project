// RUN: %python %S/Inputs/thread-local-chain.py 30000 > %t.cpp
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new}}" %t.cpp -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s

// The stores that reach a read of a local are found for the local asked only, from the read back to the stores that
// reach it (fix list 4 of Assignment 35): a chain of 30,000 locals, each initialized from the one before, is judged in
// a time and memory linear in its length, on a stack with room for its depth. The chain from the thread_local variable
// is proven; the one from a global is reported at its return.

// CHECK-NOT: warning: 'fg_Right'
// CHECK: :60009:10: warning: 'fg_Wrong' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLocal)
// CHECK-NOT: {{warning|error}}:
