// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 347, static-storage finding 1 (wording, list F made explicit): a
// function pointer or member function pointer member needs no
// DMibStaticStorage, a function never being gone; only data pointers do
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CX { int f_Get() const; int m_V = 0; };
struct CFunctions { int (*m_pfGet)(); int (CX::*m_pfMember)() const; int m_V = 0; };
struct CData { int const *m_pValue; int m_V = 0; };
TCFuture<int> fg_Functions(DMibStaticStorage CFunctions const *_p) { co_await fg_Wait(); co_return _p->m_V; } // C
TCFuture<int> fg_Data(DMibStaticStorage CData const *_p) { co_await fg_Wait(); co_return _p->m_V; } // W a data pointer not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: TCFuture coroutine 'fg_Data' uses '_p' after a suspension, but it takes it as 'const CData{{.*}}
