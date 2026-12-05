// UNSUPPORTED: system-windows
// RUN: %python %S/Inputs/va-arg-class.py 0 > %t.0.cpp
// RUN: clang-tidy %t.0.cpp --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" -- --target=x86_64-linux-gnu -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=DUMP
// RUN: sh -c "for K in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24; do %python %S/Inputs/va-arg-class.py \$K > %t.\$K.cpp && clang-tidy %t.\$K.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- --target=x86_64-linux-gnu -std=c++23 -I %S/Inputs || exit 1; done" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"

// `va_arg` of a class reads the list through its address: when the list is a register (a `va_list` parameter on
// x86-64 Linux), taking its address emits an `addr`. The read's call was emitted first and its operand added
// after, through a reference to the call's instruction: when the `addr` grew the block's instructions, the operand
// was written into freed memory (AddressSanitizer: heap-use-after-free with the call as the 17th or 35th
// instruction), and otherwise the `addr` came after the call that uses it. The address is taken first now.

// DUMP-LABEL: root f function
// DUMP: %[[LIST:[0-9]+]] = load Local(_Args)
// DUMP-NEXT: %[[ADDRESS:[0-9]+]] = addr %[[LIST]]
// DUMP-NEXT: call direct [%[[ADDRESS]]]

// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// CHECK: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
