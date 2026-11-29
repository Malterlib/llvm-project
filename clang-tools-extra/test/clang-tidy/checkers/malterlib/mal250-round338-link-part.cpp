// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 338, static-storage finding 1: in list F a class declared
// DMibIntrusiveLink is fine only as the type of a by-value member or a base;
// reached any other way (the referent itself, the pointee of an annotated
// pointer member, a template argument) it is walked like any class (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct DMibIntrusiveLink CLink { CLink *m_pNext = nullptr; int m_Value = 0; };
struct CMember { int m_Value = 0; CLink m_Link; };
struct CBased : CLink { int m_Other = 0; };
struct CPointee { DMibStaticStorage CLink const *m_pHead = nullptr; };
template <typename T> struct TCBox { int m_Value = 0; };
struct CArgument { TCBox<CLink> m_Box; };
TCFuture<int> fg_Member(DMibStaticStorage CMember const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // C
TCFuture<int> fg_Base(DMibStaticStorage CBased const *_p) { co_await fg_Wait(); co_return _p->m_Other; } // C
TCFuture<int> fg_Referent(DMibStaticStorage CLink const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Referent' uses '_p' after a suspension, but it takes it as 'const C{{.*}}
TCFuture<int> fg_Pointee(DMibStaticStorage CPointee const *_p) { co_await fg_Wait(); co_return _p->m_pHead->m_pNext != nullptr; } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: TCFuture coroutine 'fg_Pointee' uses '_p' after a suspension, but it takes it as 'const CP{{.*}}
TCFuture<int> fg_Argument(DMibStaticStorage CArgument const *_p) { co_await fg_Wait(); co_return _p->m_Box.m_Value; } // W (not reported by 4ee9b306f758)
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: TCFuture coroutine 'fg_Argument' uses '_p' after a suspension, but it takes it as 'const C{{.*}}
