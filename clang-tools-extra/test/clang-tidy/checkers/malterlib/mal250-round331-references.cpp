// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 331, thread-local finding 3 in lists A, B and E: whether a local
// reference is a reference to a slot is decided by its referent type; a
// reference to plain data bound to another such reference is followed
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; CPlain *m_pNext; };
inline CPlain g_Plain;
DMibStaticStorage CPlain const &fg_Static()
{
	CPlain const &a = g_Plain;
	CPlain const &b = a;
	return b; // C
}
CPlain &fg_Part(DMibReturnsPart() CPlain &_Plain)
{
	CPlain &a = _Plain;
	CPlain &b = a;
	return b; // C
}
struct CState : CPhaseActor
{
	void f_Change()
	{
		CPlain &a = mp_Plain;
		CPlain &b = a;
		b.m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Plain' is declared to change only while its object is made{{.*}}
	}
	DMibSetInConstructor CPlain mp_Plain;
};
