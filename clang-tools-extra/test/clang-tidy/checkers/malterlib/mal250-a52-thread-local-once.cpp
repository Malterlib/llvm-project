// UNSUPPORTED: system-windows
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 20 clang-tidy %s '-checks=-*,malterlib-thread-local-storage' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}\" -- -std=c++23 -I %S/Inputs" 2>/dev/null | FileCheck %s
// RUN: sh -c "%python %S/Inputs/run-with-time-limit.py 20 clang-tidy %s '-checks=-*,malterlib-thread-local-storage' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}\" -- -std=c++23 -I %S/Inputs" 2>/dev/null | FileCheck %s --check-prefix=COUNT

// Assignment 52 item 2 (the third lowering review's D): a namespace-scope `thread_local`'s dynamic initializer was
// spliced at EVERY access, nested ones included, so a chain of them each using the one before twice made 2^n splices
// (14 deep: 1.2 s CPU, 3.6 GB; 20 deep: past any limit). It runs at most once in a thread: a root splices it ONCE, at the
// access lowered first, in the same run-once (`once`) form a static local's has; a later access is a plain access,
// after which, as through the `once` join, it may have run. 20 deep now takes no time (the wall-time limit above).
int fg_Make();
thread_local int t0 = fg_Make();
thread_local int t1 = t0 + t0;
thread_local int t2 = t1 + t1;
thread_local int t3 = t2 + t2;
thread_local int t4 = t3 + t3;
thread_local int t5 = t4 + t4;
thread_local int t6 = t5 + t5;
thread_local int t7 = t6 + t6;
thread_local int t8 = t7 + t7;
thread_local int t9 = t8 + t8;
thread_local int t10 = t9 + t9;
thread_local int t11 = t10 + t10;
thread_local int t12 = t11 + t11;
thread_local int t13 = t12 + t12;
thread_local int t14 = t13 + t13;
thread_local int t15 = t14 + t14;
thread_local int t16 = t15 + t15;
thread_local int t17 = t16 + t16;
thread_local int t18 = t17 + t17;
thread_local int t19 = t18 + t18;
thread_local int t20 = t19 + t19;
int fg_Use() { return t20; }
// Two accesses of one: its initializer once, at the first.
thread_local int t_Config = fg_Make();
void fg_Read(int);
void fg_Twice() { fg_Read(t_Config); fg_Read(t_Config); }

// CHECK-LABEL: root fg_Use function
// CHECK-COUNT-21: once ThreadLocal(t{{[0-9]+}})
// CHECK-NOT: once
// CHECK: call direct fg_Make
// CHECK-NOT: fg_Make
// CHECK: root t_Config initializer
// CHECK-LABEL: root fg_Twice function
// CHECK: once ThreadLocal(t_Config)
// CHECK-NEXT: {{^}} B{{[0-9]+}}{{$}}
// CHECK-NEXT: call direct fg_Make
// CHECK-NOT: once
// CHECK-NOT: fg_Make
// CHECK: call direct fg_Read
// CHECK: call direct fg_Read

// COUNT: lowering-verify-roots
// COUNT-NOT: lowering-verify{{ |-at }}
