// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 52 item 3: a local proven by all its stores (localProven) was decided ONCE per root, under the state of
// the first store that asked; the proofs read of that state whether a place has its value (hasItsValue: a member in a
// constructor once its initializer ran, a declared local once its declaration ran). A later asker whose state differs
// got the first asker's answer: `m_pB = pY` reported below only because a statement expression in m_pA's initializer
// asked first, before m_pA had its value; `g_H.m_pPlain = pY` only because a store before pD's declaration asked
// first. Each set is now kept with the places the proofs asked and their answers, and used for a state with the same
// answers. The twins without the earlier asker were clean before. All correct code: C.

#include "malterlib-actor-phase.h"

struct CPlain { int m_X = 0; };
struct CHolderFirst
{
	DMibStaticStorage CPlain const *m_pA = nullptr;
	DMibStaticStorage CPlain const *m_pB = nullptr;
	CHolderFirst(DMibStaticStorage CPlain const *_p)
		: m_pA(({ CPlain const *pX = _p; pX; })) // C
	{
		CPlain const *pY = m_pA;
		m_pB = pY; // C
	}
};
struct CHolderBodyOnly
{
	DMibStaticStorage CPlain const *m_pA = nullptr;
	DMibStaticStorage CPlain const *m_pB = nullptr;
	CHolderBodyOnly(DMibStaticStorage CPlain const *_p)
		: m_pA(_p) // C
	{
		CPlain const *pY = m_pA;
		m_pB = pY; // C
	}
};
struct CHolder { DMibStaticStorage CPlain const *m_pPlain = nullptr; };
CHolder g_H;
void fg_AskedBefore(DMibStaticStorage CPlain const *_p)
{
	CPlain const *pX = _p;
	g_H.m_pPlain = pX; // C
	DMibStaticStorage CPlain const *pD = _p;
	CPlain const *pY = pD;
	g_H.m_pPlain = pY; // C
}
void fg_AskedOnce(DMibStaticStorage CPlain const *_p)
{
	DMibStaticStorage CPlain const *pD = _p;
	CPlain const *pY = pD;
	g_H.m_pPlain = pY; // C
}
