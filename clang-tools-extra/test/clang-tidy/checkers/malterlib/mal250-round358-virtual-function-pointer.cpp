// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 358, static-storage finding 2: in list F a function pointer is
// never a pointer that can be gone, a virtual function's result as much as
// a member (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CPoly { virtual int (*f_Creator() const)(); int m_X = 0; };
struct CPolyMember { virtual int (CPolyMember::*f_Method() const)(); int m_X = 0; };
struct CPolyPointer { virtual int const *f_Data() const; int m_X = 0; };
TCFuture<int> fg_Creator(DMibStaticStorage CPoly const *_p) { co_await fg_Wait(); co_return _p->m_X; } // C (reported by f9e5b751093e): a virtual function giving a function pointer
TCFuture<int> fg_Method(DMibStaticStorage CPolyMember const *_p) { co_await fg_Wait(); co_return _p->m_X; } // C: a virtual function giving a member function pointer
TCFuture<int> fg_Data(DMibStaticStorage CPolyPointer const *_p) { co_await fg_Wait(); co_return _p->m_X; } // W: control: a virtual function giving a data pointer
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_Data' uses '_p' after a suspension, but it takes it as 'const CPolyPointer *', which re{{.*}}
