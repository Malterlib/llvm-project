// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 57 item 2 (the fourth audit, P2): consumption is decided by the callee's declaration and the object's own
// value category (consumesObject), whatever made the rvalue: a cast, a C-style cast, a member of a moved holder, as
// `fg_Move` does. TCMap's explicit-object operations (`f_Xor(this tf_CThis &&_This, ...)`) take the entries of an
// rvalue object; its `&&`-qualified views and TCSet's destructive iterator empty it as they go. Lines marked // W must
// warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NMib
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &&_Value);
}

namespace NConsumption
{
	using NMib::fg_Move;

	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		struct CIteratorDestructive
		{
			explicit operator bool () const;
			void operator ++ ();
		};
		struct CEntriesDestructive
		{
			CIteratorDestructive f_GetIteratorDestructive();
		};
		struct CEntries
		{
		};

		TCMap();
		TCMap(TCMap &&_Other);
		TCMap(TCMap const &_Other);
		template <typename tf_CThis>
		TCMap f_Xor(this tf_CThis &&_This, TCMap const &_Right);
		template <typename tf_CThis>
		TCMap f_Difference(this tf_CThis &&_This, TCMap const &_Right);
		CEntries f_Entries() &;
		CEntriesDestructive f_Entries() &&;
		CIteratorDestructive f_GetIteratorDestructive() &&;
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
	};

	struct CEntry
	{
		int m_Value = 0;
	};
	using CMap = TCMap<int, CEntry>;

	struct CState
	{
		DMibActorEntries(Destroy) CMap m_Items;
	};

	struct CApp : NMib::NConcurrency::CActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		CState mp_State;

		void f_Cast(CMap const &_Other) { (void)static_cast<CMap &&>(mp_Map).f_Xor(_Other); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Xor' here without the authority of those phases on its own object (names rule N1a)
		void f_CastDifference(CMap const &_Other) { (void)static_cast<CMap &&>(mp_Map).f_Difference(_Other); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Difference' here without the authority of those phases on its own object (names rule N1a)
		void f_CStyle() { (void)((CMap &&)mp_Map).f_Xor(CMap{}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Xor' here without the authority of those phases on its own object (names rule N1a)
		void f_HolderMember() { (void)fg_Move(mp_State).m_Items.f_Xor(CMap{}); } // W: a member of a moved holder
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Xor' here without the authority of those phases on its own object (names rule N1a)
		void f_Destructive() { auto It = static_cast<CMap &&>(mp_Map).f_GetIteratorDestructive(); while (It) ++It; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_GetIteratorDestructive' here without the authority of those phases on its own object (names rule N1a)
		void f_DestructiveView() { auto It = static_cast<CMap &&>(mp_Map).f_Entries().f_GetIteratorDestructive(); while (It) ++It; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Entries' here without the authority of those phases on its own object (names rule N1a)
		void f_Moved(CMap const &_Other) { (void)fg_Move(mp_Map).f_Xor(_Other); } // W: at the move, once
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Xor' here without the authority of those phases on its own object (names rule N1a)

		void f_Lvalue(CMap const &_Other) { (void)mp_Map.f_Xor(_Other); } // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C: an lvalue is copied
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_Map' is declared to lose entries only in Destroy, but 'f_Xor' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void f_View() { (void)mp_Map.f_Entries(); } // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C: the lvalue view
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Map' is declared to lose entries only in Destroy, but 'f_Entries' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void f_HolderLvalue(CMap const &_Other) { (void)mp_State.m_Items.f_Xor(_Other); } // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_Items' is declared to lose entries only in Destroy, but 'f_Xor' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void f_ConstCast(CMap const &_Other) { (void)static_cast<CMap const &&>(mp_Map).f_Xor(_Other); } // C: a const rvalue isn't consumed
		DMibActorPhase(Destroy) void f_InPhase(CMap const &_Other) { (void)static_cast<CMap &&>(mp_Map).f_Xor(_Other); } // C: in its phase
		DMibActorPhase(Destroy) void f_HolderInPhase() { (void)fg_Move(mp_State).m_Items.f_Xor(CMap{}); } // C: in its phase
	};
}
