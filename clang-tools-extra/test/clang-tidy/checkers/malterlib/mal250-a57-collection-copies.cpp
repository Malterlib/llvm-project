// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 57 item 1 (the fourth audit, Q1): a copy of an annotated collection is a read. For a non-const lvalue
// overload resolution picks a listed container's constructor or assignment template taking a non-const reference,
// `TCMap(TCMap<...> &)`, as Malterlib's TCMap, TCSet and TCVector declare them; the lists' trust: a listed container's
// copy doesn't change its source. Moved from (an rvalue), or given to a constructor of a class no list names, it is a
// change. Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NCopies
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);

	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		TCMap();
		TCMap(TCMap &&_Other);
		TCMap(TCMap const &_Other);
		template <typename tf_CKey, typename tf_CValue>
		TCMap(TCMap<tf_CKey, tf_CValue> const &_Other);
		template <typename tf_CKey, typename tf_CValue>
		TCMap(TCMap<tf_CKey, tf_CValue> &_Other);
		template <typename tf_CKey, typename tf_CValue>
		TCMap(TCMap<tf_CKey, tf_CValue> &&_Other);
		TCMap &operator = (TCMap const &_Other);
		template <typename tf_CKey, typename tf_CValue>
		TCMap &operator = (TCMap<tf_CKey, tf_CValue> &_Other);
		template <typename tf_CKey, typename tf_CValue>
		TCMap &operator = (TCMap<tf_CKey, tf_CValue> &&_Other);
		TCMap &operator = (TCMap &&_Other);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
	};

	// As TCSet declares its copies: a forwarding reference.
	template <typename t_CKey>
	struct TCSet
	{
		TCSet();
		TCSet(TCSet &&_Other);
		TCSet(TCSet const &_Other);
		template <typename tf_COther>
		TCSet(tf_COther &&_Other);
		TCSet &operator = (TCSet &&_Other);
		TCSet &operator = (TCSet const &_Other);
		template <typename tf_COther>
		TCSet &operator = (tf_COther &&_Other);
		void f_Clear();
	};

	struct CEntry
	{
		int m_Value = 0;
	};
	using CMap = TCMap<int, CEntry>;

	// A class of no list given the map by non-const reference: what it does can't be told.
	struct CUser
	{
		CUser(CMap &_Map);
	};

	void fg_Read(CMap _Map);

	struct CApp : NMib::NConcurrency::CActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		DMibActorEntries(Destroy) TCSet<int> mp_Set;
		DMibActorEntries(Destroy) NMib::NContainer::TCVector<CEntry> mp_Vector;

		void f_Copy() { auto Copy = mp_Map; (void)Copy; } // C
		void f_CopyParens() { CMap Copy(mp_Map); (void)Copy; } // C
		void f_CopyOther() { TCMap<long, CEntry> Copy(mp_Map); (void)Copy; } // C: another instantiation of the template
		void f_Assign(CMap &_Out) { _Out = mp_Map; } // C
		void f_ByValue() { fg_Read(mp_Map); } // C
		void f_ThroughAlias() { auto &rMap = mp_Map; CMap Copy = rMap; (void)Copy; } // C
		void f_Set(TCSet<int> &_Out) { auto Copy = mp_Set; _Out = mp_Set; (void)Copy; } // C
		void f_Vector() { auto Copy = mp_Vector; (void)Copy; } // C

		void f_Moved() { auto Taken = fg_Move(mp_Map); (void)Taken; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Move', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_MovedCast() { CMap Taken(static_cast<CMap &&>(mp_Map)); (void)Taken; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
		void f_MoveAssigned(CMap &_Out) { _Out = static_cast<CMap &&>(mp_Map); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
		void f_User() { CUser User(mp_Map); (void)User; } // W: a class of no list
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'CUser', whose parameter '_Map', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_CopyThenClear() { auto Copy = mp_Map; Copy.f_Clear(); mp_Map.f_Clear(); } // W: the copy's own clear is clean, the member's isn't
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_Map' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};
}
