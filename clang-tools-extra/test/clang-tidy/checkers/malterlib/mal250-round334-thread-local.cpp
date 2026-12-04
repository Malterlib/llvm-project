// RUN: %check_clang_tidy -std=c++23 %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 334, thread-local findings 1-4 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
#pragma clang diagnostic ignored "-Wreturn-stack-address"
struct CData { int m_Value; };
struct CPlain { int m_Value; CPlain *m_pNext; };
inline thread_local CPlain t_X;
struct CView { CPlain *m_p = nullptr; ~CView(); CPlain &operator * () const; };
struct CIter { CPlain *m_p = nullptr; CPlain &operator * () const; CIter &operator ++ (); };
DMibReturnsThreadLocal CView fg_View();
DMibReturnsThreadLocal CIter fg_Iter();
DMibReturnsThreadLocal CPlain *fg_HiddenPointer();

// 1: clang's bookkeeping is looked through by the one helper.
DMibReturnsThreadLocal CView fg_ViewWrap() { return fg_View(); } // C (reported by 026fb01c1dce)
// 2: a class-typed tracked local by the shared routine.
DMibReturnsThreadLocal CIter fg_IterLocal() { CIter It = fg_Iter(); return It; } // C (reported by 026fb01c1dce)
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'fg_IterLocal' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
DMibReturnsThreadLocal CIter fg_IterChanged() { CIter It = fg_Iter(); ++It; return It; } // W stepped, proves nothing
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'fg_IterChanged' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
// 3: a reference to plain data is judged by its initializer.
DMibReturnsThreadLocal CPlain &fg_Deref() { CPlain *p = &t_X; CPlain &r = *p; return r; } // C (reported by 026fb01c1dce)
DMibReturnsThreadLocal int &fg_Field() { CPlain *p = &t_X; int &r = p->m_Value; return r; } // C (reported by 026fb01c1dce)
// 4: a reference that extends a temporary is a local holding its value.
DMibReturnsThreadLocal CPlain *fg_Extended() { CPlain *const &r = &t_X; return r; } // C (reported by 026fb01c1dce)
DMibReturnsThreadLocal CPlain *fg_ExtendedCall() { CPlain *const &r = fg_HiddenPointer(); return r; } // C (reported by 026fb01c1dce)
