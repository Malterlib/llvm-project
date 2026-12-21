// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Of two members of one class, one whose end reads or runs what it holds and that holds a view of a member declared AFTER it is
// reported at the store: the later one ends first (R56, B4).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
void fg_Use(CD const *_p);
struct CEnd { CD const *m_p = nullptr; ~CEnd() { fg_Use(m_p); } };
struct CFn { CFn(); template <typename tf_F> CFn(DMibKeepsArgument tf_F &&_f) : m_p((void *)&_f) {} CFn &operator = (CFn &&); ~CFn(); void *m_p; };
struct CPlain { CD const *m_p = nullptr; };
struct CBefore
{
	CEnd m_End;
	CFn m_f;
	CPlain m_Plain;
	CD m_D;
	void f_11() { m_Plain.m_p = &m_D; } // C [7.5.4] its end reads nothing
};
struct CAfter
{
	CD m_D;
	CEnd m_End;
	CFn m_f;
	void f_11() { m_End.m_p = &m_D; } // C [7.5.4] the holder ends first
	void f_12() { m_f = [&r = m_D] { (void)r; }; } // C [7.5.4]
};
void f_11() { CAfter Local; Local.m_End.m_p = &Local.m_D; } // C [7.5.4]
