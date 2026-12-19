// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// (Assignment 61 item 3: with the phase rows, their removals are the events the pointers are verified against: the same lines.)

// Assignment 55 item 4 (the second audit, F4 and the clearing shapes E18, E38, E30): the class rule asks for both
// annotations of a pointer member that holds entries of a member: a class declaring one DMibActorEntryCleared, like one
// declaring one DMibActorEntriesOf, has each copy and move constructor and assignment deleted or written, else a copy
// holds a pointer into the source's member (reported at the class or at the defaulted one). And by the contract's
// meaning, at a removal each declared pointer is null or tested on every way: clearing two pointers declared of the same
// member before the removal clears each; the end of the temporary of the member's own class a removal assigns
// (`Member = {}`) runs the collection's own code, like its construction; making the whole holder again where it is
// (`std::construct_at`, placement new) ends the old one whole, like `std::destroy_at`.

#include "malterlib-actor-phase.h"

namespace std
{
	template <typename t_CType>
	void destroy_at(t_CType *_pObject) { _pObject->~t_CType(); }
	template <typename t_CType, typename ...tp_CArgs>
	t_CType *construct_at(t_CType *_pObject, tp_CArgs &&...p_Args) { return ::new ((void *)_pObject) t_CType(static_cast<tp_CArgs &&>(p_Args)...); }
}
void *operator new(unsigned long, void *_pPlace) noexcept;

namespace NEntryClearedClass
{
	// A map whose objects end with code of their own, as Malterlib's.
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		TCMap();
		~TCMap();
		TCMap(TCMap const &_Other);
		TCMap(TCMap &&_Other);
		TCMap &operator = (TCMap const &_Other);
		TCMap &operator = (TCMap &&_Other);
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
	};
	struct CItem { int m_V = 0; };

	struct CState // W: copyable, its copy points into the source's map
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'CState' declares 'm_pCurrent', a member declared to hold entries of 'm_Items' (DMibActorEntryCleared), but its copy constructor has no body of its own{{.*}}
	{
		TCMap<int, CItem> m_Items;
		DMibActorEntryCleared(m_Items) CItem *m_pCurrent = nullptr;
		TCMap<int, CItem> m_Other;
	};
	struct CStateFixed // C: neither copied nor moved
	{
		CStateFixed() = default;
		CStateFixed(CStateFixed const &) = delete;
		CStateFixed &operator = (CStateFixed const &) = delete;
		TCMap<int, CItem> m_Items;
		DMibActorEntryCleared(m_Items) CItem *m_pCurrent = nullptr;
	};
	struct CTwo
	{
		CTwo() = default;
		CTwo(CTwo const &) = delete;
		CTwo &operator = (CTwo const &) = delete;
		TCMap<int, CItem> m_Items;
		DMibActorEntryCleared(m_Items) CItem *m_pFirst = nullptr;
		DMibActorEntryCleared(m_Items) CItem *m_pSecond = nullptr;
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		CStateFixed mp_State;
		CTwo mp_Two;

		void f_E18(int _Key) { mp_Two.m_pFirst = nullptr; mp_Two.m_pSecond = nullptr; mp_Two.m_Items.f_Remove(_Key); } // C: both cleared before
		void f_E18b(int _Key) { mp_Two.m_Items.f_Remove(_Key); mp_Two.m_pSecond = nullptr; mp_Two.m_pFirst = nullptr; } // C: both cleared after
		void f_E17(int _Key) { mp_Two.m_pFirst = nullptr; mp_Two.m_Items.f_Remove(_Key); } // W: one of two cleared
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_Items' loses an entry here, but 'm_pSecond', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_E38() { mp_State.m_Items = {}; mp_State.m_pCurrent = nullptr; } // C: assigned, then cleared
		void f_E38b() { mp_State.m_pCurrent = nullptr; mp_State.m_Items = {}; } // C: cleared, then assigned
		void f_E38w() { mp_State.m_Items = {}; } // W: assigned, not cleared
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' loses an entry here, but 'm_pCurrent', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_E30() { std::destroy_at(&mp_State); std::construct_at(&mp_State); } // C: the whole holder ended and made again
		void f_E30b() { new (&mp_State) CStateFixed(); } // C: the whole holder made again where it is
	};
}
