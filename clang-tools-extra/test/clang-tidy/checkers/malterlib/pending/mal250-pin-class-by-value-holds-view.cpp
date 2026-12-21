// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
CRec f_1(DMibReturnsPart() CBox *_b) { return fg_RecOf(&_b->m_Plain); } // C [6.4.9] the call is given a part
CRec f_2(DMibReturnsPart() CPlain *_p) { return fg_RecOf(_p); } // C [6.4.9] the source itself
CNested f_3(DMibReturnsPart() CBox *_b) { return fg_Nest(fg_RecOf(&_b->m_Plain)); } // C [6.4.9] nested
CRec f_4(DMibReturnsPart() CBox *_b) { CRec Rec = fg_RecOf(&_b->m_Plain); return Rec; } // C [6.4.9] through a local
void f_24() { CPlain Local; g_Rec = fg_RecOf(&Local); } // W(KEPT) [6.4.13] the record holds a view of the local
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'Local'{{.*}}
