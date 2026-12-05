// UNSUPPORTED: system-windows
// RUN: sh -c "for N in 30 31 32 33 34 35 36 37 38 39 40 41 42 43 44 45 46 47 48 49 50 51 52 53 54 55 56 57 58 59 60 61 62 63 64 ; do %python %S/Inputs/default-roots-growth.py \$N > %t.\$N.cpp && clang-tidy %t.\$N.cpp '-checks=-*,malterlib-actor-phase' -config=\"{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}\" -- -std=c++23 -I %S/Inputs || exit 1; done" 2>&1 | FileCheck %s --implicit-check-not="{{warning|error}}:"

// The defaults' roots of a translation unit (CFlowEngine::CDefaults) were kept in a map by value, and the solve of one
// held a reference to its entry: the solve adds the root of a default no root is of (a default member initializer
// clang rewrote for the use, here `__builtin_LINE()`, applied in `fg_Where`'s default argument), and when that
// insertion grew the map, the solver was stored through the reference into freed memory (AddressSanitizer:
// heap-use-after-free at 39 plain defaults on Linux) and the real entry stayed started without a solution. Each entry
// is held by its pointer now. The sizes around the map's growth: each run reports only fg_Wrong's store.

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
