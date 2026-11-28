// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-39b (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace std
{
	template <typename T> T &&move(T &_V) { return static_cast<T &&>(_V); }
	template <typename T> void swap(T &_A, T &_B) { T Tmp(std::move(_A)); _A = std::move(_B); _B = std::move(Tmp); }
	template <typename T, typename U> T exchange(T &_Obj, U &&_New) { T Old(std::move(_Obj)); _Obj = static_cast<U &&>(_New); return Old; }
}
struct CRes { CRes(); CRes(CRes &&); CRes &operator=(CRes &&); ~CRes(); };
struct CHolder
{
	CHolder();
	CHolder(CHolder &&) = default;
	CHolder &operator = (CHolder &&_Other) { return *this; }
	DMibSetInConstructor CRes m_Values;
};
struct CDefault
{
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct CA : CActor
{
	void f_Exchange()
	{
		(void)std::exchange(mp_Holder, CHolder{}); // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
	}
	void f_Swap(CHolder &_Other)
	{
		std::swap(mp_Holder, _Other); // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
	}
	void f_SwapControl(CDefault &_Other)
	{
		std::swap(mp_Default, _Other); // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path) control
	}
	CHolder mp_Holder;
	CDefault mp_Default;
};
