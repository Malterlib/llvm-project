// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-40 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NUser
{
	struct CState
	{
		DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
	};
	inline void swap(CState &, CState &) {}
	struct CPlain
	{
		DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
	};
}
namespace std::ranges
{
	namespace __swap
	{
		struct __fn
		{
			template <typename T, typename U>
			void operator () (T &&_A, U &&_B) const { swap(_A, _B); }
		};
	}
	inline constexpr __swap::__fn swap{};
}
struct CA : CActor
{
	void f_Ranges(NUser::CState &_Other)
	{
		std::ranges::swap(mp_State, _Other); // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path) (round 321 rewrite: A7: std::ranges::swap is a recognised helper)
	}
	void f_Adl(NUser::CState &_Other)
	{
		swap(mp_State, _Other); // C control
	}
	NUser::CState mp_State;
};
