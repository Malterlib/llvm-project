// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §5.14 (engine audit U7): a rule needs a function it can't
// analyse when the function refers to an annotated declaration, also only
// through braces or a designator; then the function gets the "not analysed"
// warning.
#include "malterlib-actor-phase.h"
struct CDesc { int m_Value = 0; };
struct COp { DMibStaticStorage CDesc const *m_p = nullptr; int m_X = 0; };
struct COuter { COp m_Op; int m_Z = 0; };
void f1() { CDesc Local; COuter O{.m_Op.m_p = &Local}; (void)O; }
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f2() { CDesc Local; COp Ops[2] = {[1].m_p = &Local}; (void)Ops; }
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'f2' is not analysed by the malterlib checks because it uses a designated initializer of an array element; nothing {{.*}}
void f3() { CDesc Local; COuter O{.m_Op.m_p = &Local}; COp Op{&Local}; (void)O; (void)Op; }
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void f4(int *_pF) { CDesc Local; COp Ops[2] = {[1].m_p = &Local}; COp Op{&Local}; (void)Ops; }
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'f4' is not analysed by the malterlib checks because it uses a designated initializer of an array element; nothing {{.*}}
