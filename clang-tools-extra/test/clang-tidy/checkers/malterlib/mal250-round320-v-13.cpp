// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-13: defaulted assignment through a pointer / implicit this / Base::operator=. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CHolder { DMibSetInConstructor int m_V = 0; int m_C = 0; };
struct CDerived : CHolder
{
	CDerived &operator = (CDerived const &_Other)
	{
		CHolder::operator = (_Other); // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
		return *this;
	}
	void f_Implicit(CHolder const &_O)
	{
		operator = (CDerived{}); // C (user-provided CDerived::operator=, its body verified on its own)
		this->CHolder::operator = (_O); // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
	}
};
void fg_Ptr(CHolder *p, CHolder const &_O)
{
	p->operator = (_O); // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
	p->operator = (CHolder{}); // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
	*p = CHolder{}; // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
}
struct CUser : CHolder
{
	void f_X(CHolder const &_O) { CHolder::operator = (_O); } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
};
struct CPlain
{
	DMibSetInConstructor int m_V = 0;
	void f_X(CPlain const &_O) { operator = (_O); } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
};
void fg_Ctl(CHolder &r) { r = CHolder{}; } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
