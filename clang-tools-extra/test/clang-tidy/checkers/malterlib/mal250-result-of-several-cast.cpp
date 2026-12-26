// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -fblocks -I %S/Inputs

// malterlib-cast-away-const: what a function gives that declares several sources of its result can be const by any of them (R410 (a)): of several
// parts each is asked, and where one is only reachable, or forwarded, it is judged as what nothing is declared of. W: reported; C: clean.
#include "malterlib-actor-phase.h"
struct CS { int m_n; }; struct CSlot { CS m_s; DMibReturnsPart() CS const &f_PartReach(DMibReturnsReachable() CS const &_r) const; DMibReturnsPart() CS const &f_PartPart(DMibReturnsPart() CS const &_r) const; DMibReturnsPart() CS const &f_Part() const; };
CS const &fg_PartReach(DMibReturnsPart() CS const &_a, DMibReturnsReachable() CS const &_b); CS const &fg_PartPart(DMibReturnsPart() CS const &_a, DMibReturnsPart() CS const &_b); CS const &fg_Part(DMibReturnsPart() CS const &_a, CS const &_b); CS const &fg_PartFwd(DMibReturnsPart() CS const &_a, DMibForwardsArgument CS const &_b);
void a01(CS &_r, CS const &_o) { const_cast<CS &>(fg_Part(_r, _o)).m_n = 1; } // C
void a02(CS &_r, CS const &_o) { const_cast<CS &>(fg_PartReach(_r, _o)).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: const is taken away here from what 'fg_PartReach' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can't be told; declare it so, or keep the const
void a03(CS &_r, CS const &_o) { const_cast<CS &>(fg_PartPart(_r, _o)).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: const is taken away here from what '_o' refers to, which its callers may give as const; declare '_o' DMibCastsAwayConst so that they give only what may be changed, or keep the const
void a04(CS &_r, CS &_o) { const_cast<CS &>(fg_PartPart(_r, _o)).m_n = 1; } // C
void a05(CS &_r, CS const &_o) { const_cast<CS &>(fg_PartFwd(_r, _o)).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: const is taken away here from what 'fg_PartFwd' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can't be told; declare it so, or keep the const
void a06(CSlot &_r) { const_cast<CS &>(_r.f_Part()).m_n = 1; } // C
void a07(CSlot &_r, CS const &_o) { const_cast<CS &>(_r.f_PartReach(_o)).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: const is taken away here from what 'f_PartReach' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can't be told; declare it so, or keep the const
void a08(CSlot &_r, CS const &_o) { const_cast<CS &>(_r.f_PartPart(_o)).m_n = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: const is taken away here from what '_o' refers to, which its callers may give as const; declare '_o' DMibCastsAwayConst so that they give only what may be changed, or keep the const
void a09(CSlot &_r, CS &_o) { const_cast<CS &>(_r.f_PartPart(_o)).m_n = 1; } // C
