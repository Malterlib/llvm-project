// RUN: %check_clang_tidy -check-suffix=DEFAULT -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -Wno-array-bounds
// RUN: %check_clang_tidy -check-suffix=OLD -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs -Wno-array-bounds

// Fix list 24 (the sanitizer lane, finding G): a constant index that doesn't fit in 64 bits, is negative, or is past
// what the place model names, is an element that can't be told (as a non-constant one is), never a wrapped number;
// an assertions build doesn't abort on it. Lines marked // W must warn, // C must stay clean.
#include "malterlib-actor-phase.h"
int g_Int;
int g_aStatic[16];
int g_aHuge[1ull << 40];
DMibStaticStorage int const *g_p = &g_Int;
void fg_Read(int *_pValues) { int Value = _pValues[0xffffffffffffffffULL]; g_p = &g_Int; (void)Value; } // C
void fg_Wide(int *_pValues) { g_p = &_pValues[0xffffffffffffffffULL]; } // W
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:37: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:37: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
void fg_Negative(int *_pValues) { g_p = &_pValues[-1]; } // W
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:41: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
void fg_TwoTo63(int *_pValues) { g_p = &_pValues[0x8000000000000000ULL]; } // W
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:40: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
void fg_Int128(int *_pValues) { g_p = &_pValues[static_cast<__int128>(1) << 100]; } // W
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:39: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:39: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
void fg_StaticWide() { g_p = &g_aStatic[0xffffffffffffffffULL]; } // C an element of a static array
void fg_StaticNegative() { g_p = &(g_aStatic + 4)[-1]; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
void fg_StaticInt128() { g_p = &g_aStatic[static_cast<__int128>(1) << 100]; } // C
void fg_Huge() { g_p = &g_aHuge[1ull << 39]; } // C
void fg_HugeLocal(int (&_aValues)[1ull << 40]) { g_p = &_aValues[(1ull << 40) - 1]; } // W
// CHECK-MESSAGES-DEFAULT: :[[@LINE-1]]:56: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
