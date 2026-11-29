// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, static-storage finding 2, list F: a pointer declared
// DMibStaticStorage is judged the same wherever it is: it points to const
// and what it points to is walked, also as a field of a class a virtual
// function gives by value or fills through an out-parameter (the
// can't-refer walk doesn't skip it) (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CMutable { int *m_pValue = nullptr; };
struct CRef { DMibStaticStorage CMutable const *m_p = nullptr; };
struct IByValue { virtual CRef f_Get() const = 0; };
TCFuture<int> fg_ByValue(DMibStaticStorage IByValue const *_p) { co_await fg_Wait(); co_return *_p->f_Get().m_p->m_pValue; } // W (not reported by 69332a8f6a53): the by-value result's static pointer points to what can refer
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: TCFuture coroutine 'fg_ByValue' uses '_p' after a suspension, but it takes it as 'const IB{{.*}}
struct IOut { virtual void f_Get(CRef &_Out) const = 0; };
TCFuture<int> fg_Out(DMibStaticStorage IOut const *_p) { co_await fg_Wait(); CRef Out; _p->f_Get(Out); co_return *Out.m_p->m_pValue; } // W (not reported by 69332a8f6a53): the same through an out-parameter
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: TCFuture coroutine 'fg_Out' uses '_p' after a suspension, but it takes it as 'const IOut *{{.*}}
struct IPointer { DMibStaticStorage virtual CMutable const *f_Get() const = 0; };
TCFuture<int> fg_Pointer(DMibStaticStorage IPointer const *_p) { co_await fg_Wait(); co_return *_p->f_Get()->m_pValue; } // W control: the same pointer as the virtual function's own result
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: TCFuture coroutine 'fg_Pointer' uses '_p' after a suspension, but it takes it as 'const IP{{.*}}
struct CPlain { int m_X = 0; };
struct CDeepRef { DMibStaticStorage CPlain const *m_p = nullptr; };
struct IDeep { virtual CDeepRef f_Get() const = 0; };
TCFuture<int> fg_Deep(DMibStaticStorage IDeep const *_p) { co_await fg_Wait(); co_return _p->f_Get().m_p->m_X; } // C: the static pointer's pointee is deeply static
struct CMutableRef { DMibStaticStorage CPlain *m_p = nullptr; };
struct IMutable { virtual CMutableRef f_Get() const = 0; };
TCFuture<int> fg_NotConst(DMibStaticStorage IMutable const *_p) { co_await fg_Wait(); co_return _p->f_Get().m_p->m_X; } // W (not reported by 69332a8f6a53): the static pointer points to what isn't const
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_NotConst' uses '_p' after a suspension, but it takes it as 'const I{{.*}}
