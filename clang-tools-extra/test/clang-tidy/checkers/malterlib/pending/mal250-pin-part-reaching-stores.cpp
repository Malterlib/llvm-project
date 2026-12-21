// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
CPlain *f_1(DMibReturnsPart() CBox &_b) { CPlain *p = &g_Plain; p = &_b.m_Plain; return p; } // C [2.1.2] overwritten on every way
CPlain *f_2(DMibReturnsPart() CBox &_b) { CPlain *p = &g_Plain; if (fg_B()) p = &_b.m_Plain; else p = &_b.m_Other; return p; } // C [2.1.2]
CPlain *f_3(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; CPlain *q = p; p = &g_Plain; fg_Look(p); return q; } // C [2.1.2] stored after the copy
CPlain *f_4(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; if (fg_B()) return p; p = &g_Plain; fg_Look(p); return nullptr; } // C [2.1.2] stored after the return
CPlain *f_5(DMibReturnsPart() CBox &_b) { CPlain *p = &g_Plain; p = &_b.m_Plain; try { fg_May(); } catch (...) { return p; } return nullptr; } // C [2.1.3] replaced before the try
CPlain *f_6(DMibReturnsPart() CBox &_b) { CPlain *p = &_b.m_Plain; try { fg_May(); p = &g_Plain; fg_MayNot(); } catch (...) { return p; } return nullptr; } // C [2.1.3] nothing throws after the store
CPlain *f_10(DMibReturnsPart() CBox &_b) { auto f = [&] { return &_b.m_Plain; }; return f(); } // C [3.3.4]
CPlain *f_11(DMibReturnsPart() CBox &_b) { auto f = [](CBox &_r) { return &_r.m_Plain; }; return f(_b); } // C [3.3.3]
CPlain *f_12(DMibReturnsPart() CBox &_b) { return [&r = _b] { return &r.m_Plain; }(); } // C [3.3.2]
CPlain *f_27(DMibReturnsPart() CBox &_b) { auto f = [] { return &g_Plain; }; return f(); } // W [3.3.4]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:85: warning: 'f_27' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}'f_27'{{.*}}
