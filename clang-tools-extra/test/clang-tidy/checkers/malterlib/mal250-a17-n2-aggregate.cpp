// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.5.0, after the second audit (N2): a view of an annotated
// slot carried in a struct (by value, a global, returned, captured by copy)
// leaves like the bare pointer does: what leaves is what the value carries.
#include "malterlib-actor-phase.h"
// Mechanism 2, part b: a view of an annotated slot held in a struct local, then leaving.
inline int g_X;
TCFuture<int> fg_Wait();
struct S { DMibStaticStorage int const *m_p = nullptr; };
struct CView { int const **m_pp; };
struct CView2 { int m_i; int const **m_pp; };
struct CNest { CView m_V; };
void fg_TakeView(CView _v);
void fg_TakeViewRef(CView &_v);
void fg_TakeViewCRef(CView const &_v);
void fg_TakeViewPtr(CView *_v);
void fg_TakeNest(CNest _n);
void fg_TakeView2(CView2 _v);
void fg_TakePP(int const **_pp);
CView g_View;
void k1(S &_s) { CView v{&_s.m_p}; fg_TakeView(v); } // B by value
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k2(S &_s) { CView v{&_s.m_p}; fg_TakeViewRef(v); } // B by reference
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k3(S &_s) { CView v{&_s.m_p}; fg_TakeViewCRef(v); } // B by const reference (the pointee isn't const)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k4(S &_s) { CView v{&_s.m_p}; fg_TakeViewPtr(&v); } // B by pointer
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k5(S &_s) { CView v{&_s.m_p}; g_View = v; } // B stored in a global
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
CView k6(S &_s) { CView v{&_s.m_p}; return v; } // B returned
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
CView k7(S &_s) { return CView{&_s.m_p}; } // B returned directly
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k8(S &_s) { fg_TakeView(CView{&_s.m_p}); } // B temporary given
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k9(S &_s) { CNest n{{&_s.m_p}}; fg_TakeNest(n); } // B nested
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k10(S &_s) { CView2 v{1, &_s.m_p}; fg_TakeView2(v); } // B second member
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k11(S &_s) { CView v{&_s.m_p}; fg_TakePP(v.m_pp); } // B member given (pointer)
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k12(S &_s) { CView v{nullptr}; v.m_pp = &_s.m_p; fg_TakeView(v); } // B assigned then given
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k13(S &_s) { CView v[1] = {{&_s.m_p}}; fg_TakeView(v[0]); } // B in an array
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k14(S &_s) { int const **pp = &_s.m_p; CView v{pp}; fg_TakeView(v); } // B via local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k15(S &_s) { CView v{&_s.m_p}; auto l = [v] { fg_TakeView(v); }; l(); } // B captured
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:71: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TCFuture<int> k16(S &_s) { CView v{&_s.m_p}; co_await fg_Wait(); fg_TakeView(v); co_return 0; } // B across suspension
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k17(S &_s) { CView v{&_s.m_p}; CView w = v; fg_TakeView(w); } // B copied first
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k18(S &_s) { int const **pp = &_s.m_p; fg_TakeView(CView{pp}); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k19(S &_s) { int const **pp = &_s.m_p; g_View.m_pp = pp; } // B stored into memory directly
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
