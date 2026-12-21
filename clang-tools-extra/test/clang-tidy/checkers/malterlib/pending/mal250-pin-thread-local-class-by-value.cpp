// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs

// A class by value that holds a view of thread-local data is thread-local data too (6.7.2, R29); a closure in place is a part of
// the body for a function declared DMibReturnsThreadLocal (R39, R40).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value = 0; };
struct CRec { CPlain *m_p = nullptr; };
inline CPlain g_Shared;
inline CRec g_Rec;
extern thread_local CPlain t_X;
CRec fg_RecOf(DMibReturnsPart() CPlain &_Plain);
DMibReturnsThreadLocal CPlain &fg_Hidden();
DMibReturnsThreadLocal CRec f_1() { return fg_RecOf(fg_Hidden()); } // C [6.7.2]
DMibReturnsThreadLocal CRec f_2() { return fg_RecOf(t_X); } // C [6.7.2]
DMibReturnsThreadLocal CPlain *f_3() { CPlain *p = &g_Shared; [&] { p = &t_X; }(); return p; } // C [2.1.5]
DMibReturnsThreadLocal CPlain *f_4() { auto f = [] { return &t_X; }; return f(); } // C [3.3.4]
DMibReturnsThreadLocal CPlain *f_5() { auto f = [](CPlain *_p) { return _p; }; return f(&t_X); } // C [3.3.3]
DMibReturnsThreadLocal CPlain *f_6() { return [p = &t_X] { return p; }(); } // C [3.3.2]
void f_24() { g_Rec = fg_RecOf(fg_Hidden()); } // W [6.7.2] a record that holds thread-local data stored
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
