// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A class by value that a call gives back, whose parameter is declared DMibReturnsPart(), holds a view of what was given (R29):
// returned from a function that declares the same of that source it verifies it, whatever the class; for the caller it is a view
// of the argument.
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value = 0; };
struct CBox { CPlain m_Plain; CPlain *m_pRaw = nullptr; };
struct CRec { CPlain *m_p = nullptr; int m_n = 0; };
struct CNested { CRec m_Rec; };
inline CPlain g_Plain;
inline CRec g_Rec;
CRec fg_RecOf(DMibReturnsPart() CPlain *_p);
CRec fg_RecOfUndeclared(CPlain *_p);
CNested fg_Nest(DMibReturnsPart() CRec const &_Rec);
CRec f_5(DMibReturnsPart() CBox *_b) { return CRec{&_b->m_Plain, 1}; } // C [6.4.9] made in place
CRec f_21(DMibReturnsPart() CBox *_b) { return fg_RecOf(&g_Plain); } // W [6.4.9] of something else
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'f_21' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:48: warning: 'f_21' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CRec f_22(DMibReturnsPart() CBox *_b) { return fg_RecOf(_b->m_pRaw); } // W [6.4.5] a raw pointer's object
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'f_22' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:48: warning: 'f_22' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CRec f_23(DMibReturnsPart() CBox *_b) { return fg_RecOfUndeclared(&_b->m_Plain); } // W [6.4.9] not declared
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'f_23' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:48: warning: 'f_23' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CRec f_25() { CPlain Local; return fg_RecOf(&Local); } // W(KEPT) [7.5.1]
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:45: warning: 'Local' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgu{{.*}}
int f_26() { CPlain Local; CRec Rec = fg_RecOf(&Local); return Rec.m_p->m_Value; } // C [7.5.3] stays
