// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibOwnsLinked on an intrusive collection held by value: what is linked in it belongs to the object. What a
// DMibReturnsReachable() accessor (the object form) called on such a member gives is a part of the own object (D13, as
// DMibOwnedPart's pointee and DMibReturnsPart's result), so a collection it holds is removed from with the authority of
// the object's phases; without the declaration it is any object (D5). W: reported, C: clean.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
namespace NOwnsLinked
{
	template <typename t_CData>
	struct TCIntrusiveList
	{
		DMibReturnsReachable() t_CData *f_GetFirst() const;
		void f_Insert(t_CData *_pData);
	};
}
struct CMember
{
	DMibActorEntries(Destroy) CMap m_Items;
	CMember *m_pNext = nullptr;
};
struct CApp : NMib::NConcurrency::CActor
{
	DMibOwnsLinked NOwnsLinked::TCIntrusiveList<CMember> mp_List;
	NOwnsLinked::TCIntrusiveList<CMember> mp_ListNot;

	void f_Outside() { mp_List.f_GetFirst()->m_Items.f_Clear(); } // W: not in the phase
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void fp_Owned() { mp_List.f_GetFirst()->m_Items.f_Clear(); } // C: the member owns what is linked in it
	DMibActorPhase(Destroy) void fp_OwnedLocal() { auto *pFirst = mp_List.f_GetFirst(); pFirst->m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void fp_OwnedRef() { auto &rFirst = *mp_List.f_GetFirst(); rFirst.m_Items.f_Clear(); } // C
	DMibActorPhase(Destroy) void fp_NotOwned() { mp_ListNot.f_GetFirst()->m_Items.f_Clear(); } // W: only reachable: any object
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void fp_NotOwnedLocal() { auto *pFirst = mp_ListNot.f_GetFirst(); pFirst->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
