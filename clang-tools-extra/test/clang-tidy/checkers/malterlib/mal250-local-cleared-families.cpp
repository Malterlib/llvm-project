// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibActorEntryCleared (names rule N4): the shapes of the remote cleared family (the families at 2924b77d298b against
// main: losses and new false reports, all right since 0522e5f0e8ee), one line each, with the family's name of the shape
// (producer|transport|consumer|context) beside it. W reported, C clean.
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
namespace NCleared
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using CKey = t_CKey;
		using CValue = t_CValue;
		TCMap();
		TCMap(TCMap &&);
		TCMap &operator = (TCMap &&);
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue *f_FindEqual(t_CKey const &_Key);
		t_CValue const *f_FindEqual(t_CKey const &_Key) const;
		bool f_Remove(t_CKey const &_Key);
		void f_Remove(t_CValue *_pValue);
		void f_Clear();
	};
	template <typename t_CValue>
	struct TCLinkedList
	{
		using CValue = t_CValue;
		t_CValue &f_GetFirst();
		void f_Remove(t_CValue &_Member);
		void f_Clear();
	};
}
struct CEntry { int m_V = 0; };
template <typename F> void fg_Keep(F &&_f);
using CItems = NCleared::TCMap<CStr, CEntry>;

struct C : CActor
{
	CItems mp_Items;
	NCleared::TCLinkedList<CEntry> mp_List;
	DMibActorEntryCleared(mp_Items) CEntry *mp_pPrimary = nullptr;
	DMibActorEntryCleared(mp_List) CEntry *mp_pLast = nullptr;
	CEntry *mp_pOther = nullptr;
	int m_n = 0;

	// Losses (main reports, the branch at 2924b77d298b was silent): reported.
	void f_PointerToMember() { auto pm = &C::mp_Items; (this->*pm).f_Clear(); } // W pointer-to-member|nothing|none|member
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: a pointer to 'mp_Items', a member whose entries 'mp_pPrimary' is declared to be cleared with (DMibActorEntryCleared), is taken here, through which it can be changed anywhere; use the member directly, or take a pointer to const
	void f_PointerToMemberNullAfter(bool _bFlag) { auto pm = &C::mp_Items; (this->*pm).f_Clear(); mp_pPrimary = nullptr; } // W pointer-to-member|nothing|null-after|member
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: a pointer to 'mp_Items', a member whose entries 'mp_pPrimary' is declared to be cleared with (DMibActorEntryCleared), is taken here, through which it can be changed anywhere; use the member directly, or take a pointer to const
	void f_PointerToMemberNullBefore(bool _bFlag) { mp_pPrimary = nullptr; auto pm = &C::mp_Items; (this->*pm).f_Clear(); } // W pointer-to-member|nothing|null-before|member
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: a pointer to 'mp_Items', a member whose entries 'mp_pPrimary' is declared to be cleared with (DMibActorEntryCleared), is taken here, through which it can be changed anywhere; use the member directly, or take a pointer to const
	void f_PointerToMemberOtherPointer(bool _bFlag) { mp_pOther = nullptr; auto pm = &C::mp_Items; (this->*pm).f_Clear(); } // W pointer-to-member|nothing|other-pointer|member
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: a pointer to 'mp_Items', a member whose entries 'mp_pPrimary' is declared to be cleared with (DMibActorEntryCleared), is taken here, through which it can be changed anywhere; use the member directly, or take a pointer to const
	void f_PointerToMemberUnrelatedCondition(bool _bFlag) { if (_bFlag) mp_pPrimary = nullptr; auto pm = &C::mp_Items; (this->*pm).f_Clear(); } // W pointer-to-member|nothing|unrelated-condition|member
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: a pointer to 'mp_Items', a member whose entries 'mp_pPrimary' is declared to be cleared with (DMibActorEntryCleared), is taken here, through which it can be changed anywhere; use the member directly, or take a pointer to const
	void f_PointerToMemberWrongEntry(bool _bFlag) { if (mp_pOther == mp_pPrimary) mp_pPrimary = nullptr; auto pm = &C::mp_Items; (this->*pm).f_Clear(); } // W pointer-to-member|nothing|wrong-entry|member
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: a pointer to 'mp_Items', a member whose entries 'mp_pPrimary' is declared to be cleared with (DMibActorEntryCleared), is taken here, through which it can be changed anywhere; use the member directly, or take a pointer to const
	void f_MoveOutFn() { auto Moved = fg_Move(mp_Items); (void)Moved; } // W move-out-fn|nothing|none|member
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)

	// New false reports at 2924b77d298b: clean.
	void f_RefTestBefore() { auto &E = mp_List.f_GetFirst(); if (&E == mp_pLast) mp_pLast = nullptr; mp_List.f_Remove(E); } // C ref-local|nothing|test-before|member
	void f_RefTestNotNe() { auto &E = mp_List.f_GetFirst(); if (!(mp_pLast != &E)) mp_pLast = nullptr; mp_List.f_Remove(E); } // C ref-local|nothing|test-not-ne|member
	void f_PtrTestBefore(CStr _Key) { auto *pE = mp_Items.f_FindEqual(_Key); if (!pE) return; if (pE == mp_pPrimary) mp_pPrimary = nullptr; mp_Items.f_Remove(pE); } // C ptr-local|nothing|test-before|member
	void f_LeavesClear() { auto f = [this] { mp_Items.f_Clear(); m_n = 1; mp_pPrimary = nullptr; }; fg_Keep(f); } // C clear|member-int|null-after|lambda-leaves
	void f_LeavesAssign() { auto f = [this] { mp_Items = CItems(); m_n = 1; mp_pPrimary = nullptr; }; fg_Keep(f); } // C assign|member-int|null-after|lambda-leaves
	void f_LeavesKey(CStr _Key) { auto f = [this, _Key] { mp_Items.f_Remove(_Key); m_n = 1; mp_pPrimary = nullptr; }; fg_Keep(f); } // C key|member-int|null-after|lambda-leaves
	void f_LeavesMoveOut() { auto f = [this] { auto Moved = static_cast<CItems &&>(mp_Items); (void)Moved; m_n = 1; mp_pPrimary = nullptr; }; fg_Keep(f); } // C move-out|member-int|null-after|lambda-leaves
	void f_LeavesOther(C &_Other) { auto f = [&_Other] { _Other.mp_Items.f_Clear(); _Other.m_n = 1; _Other.mp_pPrimary = nullptr; }; fg_Keep(f); } // C other-object|member-int|null-after|lambda-leaves

	// Main's false reports the branch doesn't make: clean.
	void f_PtrTestAfter(CStr _Key) { auto *pE = mp_Items.f_FindEqual(_Key); if (!pE) return; mp_Items.f_Remove(pE); if (pE == mp_pPrimary) mp_pPrimary = nullptr; } // C ptr-local|nothing|test-after|member
};
