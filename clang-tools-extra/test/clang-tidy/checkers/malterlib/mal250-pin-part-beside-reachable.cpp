// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A function with a part source and a reachable source: each return is answered by one of them, and what is only reached from the
// part source is answered by neither.
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value = 0; CPlain *m_pNext = nullptr; };
struct CBox { CPlain m_Plain; CPlain m_Array[4]; CPlain *m_pRaw = nullptr; CPlain &m_Ref; };
CPlain *f_3(DMibReturnsReachable() CPlain &_a, DMibReturnsPart() CBox &_b) { return &_b.m_Ref; } // W [6.5.3] a reference member's referent
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:85: warning: 'f_3' is declared to return a part of, or what is reachable from, what it is given (DMibReturnsPart, DMibReturnsReachable), but what it retu{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:85: warning: 'f_3' is declared to return a part of, or what is reachable from, what it is given (DMibReturnsPart, DMibReturnsReachable), but what it retu{{.*}}
CPlain *f_4(DMibReturnsReachable() CPlain &_a, DMibReturnsPart() CBox &_b, bool _c) { return _c ? _a.m_pNext : _b.m_pRaw; } // W [6.5.3] one arm
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:94: warning: 'f_4' is declared to return a part of, or what is reachable from, what it is given (DMibReturnsPart, DMibReturnsReachable), but what it retu{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:94: warning: 'f_4' is declared to return a part of, or what is reachable from, what it is given (DMibReturnsPart, DMibReturnsReachable), but what it retu{{.*}}
CPlain *f_11(DMibReturnsReachable() CPlain &_a, DMibReturnsPart() CBox &_b) { return _a.m_pNext; } // C [6.5.3] by the reachable source
CPlain *f_12(DMibReturnsReachable() CPlain &_a, DMibReturnsPart() CBox &_b) { return &_b.m_Array[1]; } // C [6.5.3] by the part source
CPlain *f_13(DMibReturnsReachable() CPlain &_a, DMibReturnsPart() CBox &_b, bool _c) { return _c ? _a.m_pNext->m_pNext : &_b.m_Plain; } // C [6.5.3] each arm by its own
CPlain *f_14(DMibReturnsReachable() CPlain &_a, DMibReturnsReachable() CBox &_b) { return _b.m_pRaw; } // C [6.5.2] both reachable
