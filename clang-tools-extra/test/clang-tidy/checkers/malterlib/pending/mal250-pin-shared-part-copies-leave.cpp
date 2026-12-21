// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	DMibReturnsPart() char const *f_TextHere() const { return m_pData->m_Text; } // C [6.4.7] a part of the object for lifetime
	DMibSharedPart CData *m_pData = nullptr;
};
struct CLocalHolder { CShares m_Shares; };
inline char const *g_pText = nullptr;
inline TCFunction<void ()> g_f;
CShares f_1(CShares const &_From) { CShares Local(_From); g_pText = Local.f_Text(); return Local; } // C [7.6.2] a copy returned
void f_2(CShares const &_From) { CShares Local(_From); g_pText = Local.f_Text(); g_f = [Local] { (void)Local; }; } // C [7.6.2] captured by copy by a closure that leaves
