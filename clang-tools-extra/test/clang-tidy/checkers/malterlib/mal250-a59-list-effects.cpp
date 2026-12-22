// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='warning:'

// The calls on a collection whose container the options' lists describe (code that can't be annotated): each
// judged by the list's effect at the call; a function the lists don't name that isn't const needs authority.
#include "malterlib-actor-phase.h"

namespace NMib
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
}
namespace NL
{
	using NMib::fg_Move;
	template <typename t_CType>
	void fg_TakeRef(t_CType &_Value);
	template <typename t_CType>
	void fg_TakeConst(t_CType const &_Value);
	struct CE { int m_V = 0; };
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		struct CIterator
		{
			void f_Remove();
		};
		TCMap();
		TCMap(TCMap &&_Other);
		TCMap(TCMap const &_Other);
		~TCMap();
		TCMap &operator = (TCMap &&_Other);
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
		int f_GetLen() const;
		CIterator f_GetIterator();
		template <typename tf_CThis>
		TCMap f_Xor(this tf_CThis &&_This, TCMap const &_Right);
		TCMap &operator -= (TCMap const &_Other);
		TCMap &operator += (TCMap const &_Other);
		template <typename tf_FVisit>
		void f_ForEach(tf_FVisit &&_fVisit) {}
	};
}
using CMap = NL::TCMap<int, NL::CE>;
struct CActorA : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_Calls();
};

void CActorA::f_Calls()
{
	mp_M.f_Remove(1);
// CHECK: :[[@LINE-1]]:2: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	mp_M.f_Clear();
// CHECK: :[[@LINE-1]]:2: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	(void)mp_M.f_GetLen();
	(void)mp_M.f_FindEqual(1);
	(void)mp_M[1];
	mp_M = {};
// CHECK: :[[@LINE-1]]:2: warning: 'mp_M' is declared to lose entries only in Destroy, but it is assigned here without the authority of those phases on its own object (names rule N1e)
	mp_M -= CMap();
// CHECK: :[[@LINE-1]]:2: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator-=' here without the authority of those phases on its own object (names rule N1a)
	mp_M += CMap();
	(void)mp_M.f_GetIterator();
	mp_M.f_ForEach([](auto &) {});
// CHECK: :[[@LINE-1]]:2: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_ForEach' is called on it here, which the lists don't say keeps its entries (names rule N1a)
	(void)mp_M.f_Xor(CMap());
// CHECK: :[[@LINE-1]]:8: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Xor' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
	(void)NL::fg_Move(mp_M).f_Xor(CMap());
// CHECK: :[[@LINE-1]]:8: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Xor' here without the authority of those phases on its own object (names rule N1a)
	auto Copy = mp_M;
	auto Taken = NL::fg_Move(mp_M);
// CHECK: :[[@LINE-1]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
	NL::fg_TakeRef(mp_M);
// CHECK: :[[@LINE-1]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeRef', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	NL::fg_TakeConst(mp_M);
	mp_M.~TCMap();
// CHECK: :[[@LINE-1]]:2: warning: 'mp_M' is declared to lose entries only in Destroy, but it is ended here without the authority of those phases on its own object (names rule N1e)
}
