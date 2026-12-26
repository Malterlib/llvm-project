// The precompiled header of plugin-pch-header-facts.cpp.
#pragma once
#include "malterlib-actor-phase.h"

namespace NHeaderFacts
{
	int *fg_Other();

	struct CPart
	{
		int m_Value = 0;
#ifdef WRONG
		DMibReturnsPart(m_Value) int *f_Get() { return fg_Other(); }
#endif
	};

	// Judged with what instantiates it.
	template <typename t_CValue>
	struct TCPart
	{
		t_CValue m_Value;
		DMibReturnsPart(m_Value) int *f_Get() { return fg_Other(); }
	};

	// What a unit that names neither derived class is told of them.
	struct CBase
	{
		virtual ~CBase();
	};
	struct CMiddle : CBase
	{
	};
	struct CHolder : CMiddle
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
	};
	struct CPlainBase
	{
		virtual ~CPlainBase();
	};
	struct CPlain : CPlainBase
	{
		int m_Value = 0;
	};

	// An iterator that only the body tells, instantiated where it is called.
	template <typename t_CValue>
	struct TCRange
	{
		struct CIterator
		{
			t_CValue *m_pValue;
		};
		auto begin() { return CIterator{&m_Value}; }
		auto end() { return CIterator{&m_Value + 1}; }
		t_CValue m_Value;
	};
	struct CRanges
	{
		TCRange<int> m_Range;
	};

	// A closure of the header whose call operator the unit instantiates.
	inline constexpr auto g_fGeneric = [](auto *_pValue) { return _pValue; };
}
