// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-37 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CInner
{
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct CWrapper
{
	CInner &m_rRef;
};
struct CA : CActor
{
	void f_Local(CInner const &_Other)
	{
		CWrapper Local{mp_Inner};
		Local.m_rRef = _Other; // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
	}
	static void fs_Update(CWrapper _Local, CInner const &_Other)
	{
		_Local.m_rRef = _Other; // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
	}
	CInner mp_Inner;
};
