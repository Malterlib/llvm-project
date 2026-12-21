// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Beside mal250-shared-part.cpp: whatever holds a copy of an object whose pointer member is declared DMibSharedPart keeps what it
// points to (7.6.1, 7.6.2), also a copy returned and one captured by a closure that leaves; a copy that stays local doesn't.
#include "malterlib-actor-phase.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#endif
struct CData { int m_nRefs = 0; char m_Text[8] = {}; };
struct CShares
{
	CShares();
	CShares(CShares const &_Other);
	CShares &operator = (CShares const &_Other);
	~CShares();
	DMibReturnsPart() char const *f_Text() const;
	DMibSharedPart CData *m_pData = nullptr;
};
struct CLocalHolder { CShares m_Shares; };
inline char const *g_pText = nullptr;
inline TCFunction<void ()> g_f;
void f_21(CShares const &_From) { CShares Local(_From); g_pText = Local.f_Text(); } // W [7.6.2] no share left
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'Local' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgu{{.*}}
void f_22(CShares const &_From) { CShares Local(_From); CLocalHolder H; H.m_Shares = Local; g_pText = Local.f_Text(); } // W [7.6.2] a copy into a member of a local
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'Local' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgu{{.*}}
void f_23(CShares const &_From) { CShares Local(_From); g_pText = Local.f_Text(); auto f = [Local] { (void)Local; }; f(); } // W [7.6.2] by a closure that stays
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'Local' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgu{{.*}}
