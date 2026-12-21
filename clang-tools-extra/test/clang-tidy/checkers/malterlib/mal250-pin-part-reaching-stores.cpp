// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// DMibReturnsPart proves a local by the stores that REACH the return, not by all of them (g1 C-2); a handler sees only the
// values that can reach it (g1 C-3); a local reference is another name of the local (R28); a closure in place is a part of the
// body (R32, R39, R40).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CPlain { int m_Value = 0; };
struct CBox { CPlain m_Plain; CPlain m_Other; };
inline CPlain g_Plain;
bool fg_B();
void fg_May();
void fg_MayNot() noexcept;
void fg_Look(CPlain *_p);
template <typename tf_F> void fg_Later(tf_F _f) { (void)_f; }
CPlain *f_7(DMibReturnsPart() CBox &_b) { CPlain *p = nullptr; CPlain *&r = p; r = &_b.m_Plain; return p; } // C [2.2.1]
CPlain *f_8(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; CPlain *const &r = p; return r; } // C [2.2.1]
CPlain *f_9(DMibReturnsPart() CBox &_b) { CPlain *p = nullptr; [&] { p = &_b.m_Plain; }(); return p; } // C [2.1.5]
CPlain *f_13(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; [&] { fg_Look(p); }(); return p; } // C [2.1.5]
CPlain *f_21(DMibReturnsPart() CBox &_b) { CPlain *p = &g_Plain; if (fg_B()) p = &_b.m_Plain; return p; } // W [2.1.2] on one way only
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:102: warning: 'f_21' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:102: warning: 'f_21' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CPlain *f_22(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; p = &g_Plain; return p; } // W [2.1.2]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:90: warning: 'f_22' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:90: warning: 'f_22' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CPlain *f_23(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; for (int i = 0; i < 2; ++i) { if (i) return p; p = &g_Plain; } return nullptr; } // W [2.1.2] an earlier round's store
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:113: warning: 'f_23' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:113: warning: 'f_23' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CPlain *f_24(DMibReturnsPart() CBox &_b) { CPlain *p = &g_Plain; try { fg_May(); p = &_b.m_Plain; } catch (...) { return p; } return nullptr; } // W [2.1.3] the value before the store
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:122: warning: 'f_24' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:122: warning: 'f_24' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CPlain *f_25(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; try { p = &g_Plain; fg_May(); p = &_b.m_Plain; } catch (...) { return p; } return nullptr; } // W [2.1.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:139: warning: 'f_25' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:139: warning: 'f_25' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CPlain *f_26(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; CPlain *&r = p; r = &g_Plain; return p; } // W [2.2.1]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:106: warning: 'f_26' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:106: warning: 'f_26' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
CPlain *f_28(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; fg_Later([&] { p = &g_Plain; }); return p; } // W [2.1.5] a closure that leaves
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:109: warning: 'f_28' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:79: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:109: warning: 'f_28' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
