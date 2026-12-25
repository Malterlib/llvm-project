// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 326: DMibReturnsThreadLocal and DMibReturnsGivenThreadLocal on a
// coroutine are a misuse, reported at the declaration and credited nowhere;
// no co_return is verified for them (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
CPlain g_Shared;
DMibReturnsThreadLocal TCFuture<CPlain *> fg_CoCalling() { co_return &g_Shared; } // W at the declaration only
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'fg_CoCalling' is a coroutine declared DMibReturnsThreadLocal, which on a coroutine is a misuse{{.*}}
DMibReturnsGivenThreadLocal TCFuture<CPlain *> fg_CoGiven(int _ThreadID) { co_return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'fg_CoGiven' is a coroutine declared DMibReturnsGivenThreadLocal, which on a coroutine is a misuse{{.*}}
DMibReturnsThreadLocal CPlain *fg_Plain(); // C
DMibReturnsGivenThreadLocal TCFuture<CPlain *> fg_CoGivenDeclared(int _ThreadID); // W its result has a promise: by its declaration it may be a coroutine, a body here or not (R355 (c))
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'fg_CoGivenDeclared' is declared DMibReturnsGivenThreadLocal, but what it returns is a type with a promise, so by its declaration it may be a{{.*}}
