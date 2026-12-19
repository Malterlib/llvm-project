// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A listed container's own code, and an owner's (D3), is never
// lowered: the lists and the owner facts decide what its calls give, store and convert, and the phase rule doesn't judge
// its body; what the user's code gives it is judged at the user's call (`fs_GetKey` of a holder value: its body converts the
// value's address to the node's, reported as a change at the user's call; nothing is reported inside the map's own
// templates). W: reported; C: not.

#include "malterlib-actor-phase.h"

namespace NA76
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		struct CNode { t_CKey m_Key; t_CValue m_Value; };
		// The key of an entry: the node its value is in (a conversion of the value's address).
		static t_CKey const &fs_GetKey(t_CValue const &_Value)
		{
			return reinterpret_cast<CNode const *>(reinterpret_cast<char const *>(&_Value) - sizeof(t_CKey))->m_Key;
		}
		t_CValue *f_FindEqual(t_CKey const &_Key);
		void f_Clear();
		// The container's own code, given what the user passes it: not lowered (its body clears what it is given).
		void f_TakeOver(t_CValue &_Value) { _Value = t_CValue(); } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Inner' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		// (Reported at the user's call, not in the container's own code.)
	};
}

struct CHolder
{
	DMibActorEntries(Destroy) TCMap<int, int> m_Inner;
};

struct CApp : CActor
{
	NA76::TCMap<int, CHolder> mp_Holders;
	int f_Key()
	{
		if (CHolder *pHolder = mp_Holders.f_FindEqual(1))
			return NA76::TCMap<int, CHolder>::fs_GetKey(*pHolder); // C (F3: a key of an entry, read)
		return 0;
	}
	void f_Give()
	{
		if (CHolder *pHolder = mp_Holders.f_FindEqual(2))
			mp_Holders.f_TakeOver(*pHolder); // W: a holder given changeable to the container's member function
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Inner' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
	}
};
