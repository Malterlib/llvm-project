// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 79 item 2 (the second real-code edit audit's causes; the coordinator's decisions). F1's variant: a by-copy
// pointer capture is followed into the closure's body at any closure depth, also when the closure's root can't name
// what it points to (an enclosing closure's capture, a parameter's pointee): the body judges what it does with it by
// its type. F7: an entry whose list can't be told given to the receiving list's own removing function (`f_Remove`) is a
// removal from that list only; the by-type rule is of another list's unlinking function (`f_InsertAfter`). W: reported;
// C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CInternal
{
	DMibActorEntries(Destroy) CMap m_Cache;
	bool m_bClosed = false;
	void f_Wipe() { m_Cache.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Cache' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void fp_Call(CInternal &_Timer);
};
void fg_Later(TCFunction<void ()> _f);
struct CApp : CPhaseActor
{
	CInternal *mp_pInternal = nullptr;
	// A closure made in a closure, capturing by copy a pointer the outer closure made of its own capture.
	void f_V1() { auto &Internal = *mp_pInternal; fg_Later([&] { auto pInternal = &Internal; fg_Later([pInternal] { (void)pInternal->m_bClosed; }); }); } // C
	void f_V2() { auto &Internal = *mp_pInternal; fg_Later([&] { auto pInternal = &Internal; fg_Later([pInternal] { pInternal->m_Cache.f_Clear(); }); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'm_Cache' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// A pointer to the collection itself the closure can't name: judged at the capture (no member to name in the body).
	CMap *mp_pOther = nullptr;
	DMibActorEntries(Destroy) CMap mp_Items;
	void f_V4(bool _b) { CMap &X = _b ? *mp_pOther : mp_Items; fg_Later([pA = &X] { pA->f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	// F6's entry-only result: a lookup that gives an entry may give null; the branch on it is still taken.
	CMap mp_Plain;
	void f_V5() { if (!mp_Plain.f_FindEqual(1)) mp_Items.f_Remove(2); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	// The body calls a function that removes: reported there (f_Wipe).
	void f_V3() { auto &Internal = *mp_pInternal; fg_Later([&] { auto pInternal = &Internal; fg_Later([pInternal] { pInternal->f_Wipe(); }); }); } // C
};
// An init-capture of a parameter's address and a parameter pointer captured by copy.
void CInternal::fp_Call(CInternal &_Timer)
{
	fg_Later([this, pTimer = &_Timer] { (void)pTimer->m_bClosed; }); // C
	fg_Later([this, pTimer = &_Timer] { pTimer->m_Cache.f_Remove(1); }); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Cache' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
}
void fg_Param(CInternal *_pNotification) { fg_Later([_pNotification] { (void)_pNotification->m_bClosed; }); } // C
void fg_Param2(CInternal *_pNotification) { fg_Later([_pNotification] { _pNotification->m_Cache.f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_Cache' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)

namespace NUnlinking
{
	template <typename t_CData>
	struct TCLinkedList
	{
		struct CIterator {};
		t_CData &f_GetFirst();
		t_CData &f_InsertAfter(t_CData *_pToInsert, t_CData const &_InsertAfter);
		void f_Remove(t_CData &_Member);
		CIterator f_Extract(t_CData &_Member);
	};
	struct CEntry { int m_Value = 0; };
	struct CApp2 : CActor
	{
		DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Oneshot;
		TCLinkedList<CEntry> mp_Exact;
		// F7: the entry removed from the unannotated list by its own removing function, which unlinks it from whatever
		// list it is in: the parameter must be declared DMibUnlinksEntry (impl82, the coordinator's decision (b)1).
		void f_RemoveExact(CEntry &_Entry) { mp_Exact.f_Remove(_Entry); } // W [impl82 R3 (b)1(ii); C before]
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_Entry' is given to what unlinks it; declare it DMibUnlinksEntry so that callers give only entries they may remove (names rule N1a)
		void f_ExtractExact(CEntry &_Entry) { (void)mp_Exact.f_Extract(_Entry); } // W [impl82 R3 (b)1(ii); C before]
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_Entry' is given to what unlinks it; declare it DMibUnlinksEntry so that callers give only entries they may remove (names rule N1a)
		void f_RemoveExactDeclared(DMibUnlinksEntry CEntry &_Entry) { mp_Exact.f_Remove(_Entry); } // C
		// Another list's unlinking function: the parameter isn't declared.
		void f_MoveIntoExact(CEntry *_pEntry) { mp_Exact.f_InsertAfter(_pEntry, mp_Exact.f_GetFirst()); } // W [impl82 R3 (b)1(ii)]
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_pEntry' is given to what unlinks it; declare it DMibUnlinksEntry so that callers give only entries they may remove (names rule N1a)
		// The annotated list's own removal: its removal; the parameter isn't declared.
		void f_RemoveOneshot(CEntry &_Entry) { mp_Oneshot.f_Remove(_Entry); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_Oneshot' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: '_Entry' is given to what unlinks it; declare it DMibUnlinksEntry so that callers give only entries they may remove (names rule N1a)
	};
}
