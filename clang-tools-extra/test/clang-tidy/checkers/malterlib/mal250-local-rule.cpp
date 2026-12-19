// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --implicit-check-not='warning:' %s

// The local rule of DMibActorEntries on the flow engine: each name of
// an annotated collection is followed within one function body (registers, locals, iterators and views in locals,
// closures called where they are made); every use is judged by what is done with it, and at every boundary the
// receiving declaration decides. `// W` reported, `// C` clean.
#include "malterlib-actor-phase.h"
extern "C" void *memset(void *, int, unsigned long);
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;

void fg_Take(CMap &_Items);
void fg_Other();
void fg_TakeIterator(CMap::CIterator const &_It);
void fg_TakeDeclared(DMibActorEntries(Destroy) CMap &_Items);
struct CEntry { int m_Value = 0; };
template <typename t_CData>
struct DMibEntryContainer(t_CData) DMibIntrusiveCollection TCRing
{
	DMibAddsEntry t_CData &f_InsertAfter(DMibUnlinksEntry t_CData *_pToInsert, t_CData *_pAfter);
	DMibGivesEntry t_CData *f_GetFirst();
};
struct CState { DMibActorEntries(Destroy) CMap m_Items; };

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	DMibActorEntries(Destroy) TCRing<CEntry> mp_List;
	TCRing<CEntry> mp_Scratch;
	CState mp_State;
	CMap *mp_pKept = nullptr;
	TCFunction<void ()> mp_fKept;

	CApp() { mp_Items.f_Clear(); mp_State.m_Items.f_Clear(); } // C: the constructor on its own object, by value
	DMibActorPhase(Destroy) void fp_Clear() { mp_Items.f_Clear(); } // C: a phase function on its own object
	void f_Remove() { mp_Items.f_Remove(1); } // W
	// CHECK: :[[@LINE-1]]:20: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_Pointer() { CMap *p = &mp_Items; p->f_Clear(); } // W: through a local pointer
	// CHECK: :[[@LINE-1]]:42: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without
	void f_Iterator() { auto It = mp_Items.f_GetIterator(); ++It; It.f_Remove(); } // W: through an iterator local
	// CHECK: :[[@LINE-1]]:64: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without
	void f_IteratorAway() { auto It = mp_Items.f_GetIterator(); fg_TakeIterator(It); } // W: an iterator crosses a boundary
	// CHECK: :[[@LINE-1]]:78: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it DMibActorEntries
	void f_Given() { fg_Take(mp_Items); } // W: a boundary, undeclared
	// CHECK: :[[@LINE-1]]:27: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Take', whose parameter '_Items', which doesn't declare it DMibActorEntries
	void f_GivenDeclared() { fg_TakeDeclared(mp_Items); } // C: the parameter declared
	void f_GivenDropped() { fg_Take(fg_Unannotated(mp_Items)); } // C: handed on explicitly
	void f_Kept() { mp_pKept = &mp_Items; } // W: kept in a member, undeclared
	// CHECK: :[[@LINE-1]]:30: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'mp_pKept', which doesn't declare it DMibActorEntries
	CMap &f_Returned() { return mp_Items; } // W: returned, undeclared
	// CHECK: :[[@LINE-1]]:30: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is returned here by 'f_Returned', which doesn't declare it DMibActorEntries
	void f_Captured() { CMap *p = &mp_Items; mp_fKept = [p] { p->f_Clear(); }; } // W: captured by a closure that can run later
	// CHECK: :[[@LINE-1]]:55: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later
	void f_InPlace() { CMap *p = &mp_Items; [p] { p->f_Clear(); }(); } // W: a closure called in place is the body's
	// CHECK: :[[@LINE-1]]:48: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without
	void f_Read() { CMap const *p = &mp_Items; (void)p->f_FindEqual(1); fg_Take(fg_Unannotated(mp_Items)); } // C
	void f_ConstAway() { CMap const &r = mp_Items; const_cast<CMap &>(r).f_Clear(); } // W
	// CHECK: :[[@LINE-1]]:49: warning: 'mp_Items' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f)
	void f_Bytes() { memset(&mp_Items, 0, sizeof(mp_Items)); } // W
	// CHECK: :[[@LINE-1]]:26: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is converted here
	void f_Unlinked() { mp_Scratch.f_InsertAfter(mp_List.f_GetFirst(), mp_Scratch.f_GetFirst()); } // W: an entry unlinked
	// CHECK: :[[@LINE-1]]:22: warning: 'mp_List' is declared to lose entries only in Destroy, but it loses an entry to 'f_InsertAfter', which unlinks it from the list it is in here without
	void f_Other(CApp *_pOther) { _pOther->mp_Items.f_Clear(); } // W: another object
	// CHECK: :[[@LINE-1]]:32: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without
	DMibActorPhase(Destroy) void fp_Other(CApp *_pOther) { _pOther->mp_Items.f_Clear(); } // C: a declared phase function's parameter (its callers are judged)
	DMibActorPhase(Destroy) void fp_CallOther(CApp *_pOther) { fp_Other(_pOther); fp_Other(this); } // C: its own parameter, its own object
	void f_Accessor() { f_Items().f_Clear(); } // W: what a call gives is any object's
	// CHECK: :[[@LINE-1]]:22: warning: 'f_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without
	DMibActorPhase(Destroy) void fp_Accessor() { f_Items().f_Clear(); } // W: also in a phase function (D5)
	// CHECK: :[[@LINE-1]]:47: warning: 'f_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without
	DMibActorEntries(Destroy) CMap &f_Items() { return mp_Items; } // C: the result declared
	void f_LocalClosure() { auto &r = mp_Items; auto f = [&] { r.f_Clear(); }; f(); } // W: a closure only called here is the body's (D2)
	// CHECK: :[[@LINE-1]]:61: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without
	void f_MoveRead() { auto &&r = fg_Move(mp_Items); (void)r.f_FindEqual(1); } // C: a move alone moves nothing (D8)
	void f_Own() { CState Local; Local.m_Items.f_Clear(); CState *p = &Local; p->m_Items.f_Clear(); } // C: its own storage
	void f_Moved() { auto Moved = fg_Move(mp_Items); (void)Moved; } // W
	// CHECK: :[[@LINE-1]]:32: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is moved from here without
	void f_Range() { for (auto &Entry : mp_Items) (void)Entry; } // C: iterated by the language
	void f_Dead() { if constexpr (false) { auto f = [this] { mp_Items.f_Clear(); }; (void)f; } } // C: discarded
};

// Holders by their type: what holds an annotated collection or a phase flag, replaced, moved out, ended, made again or
// its address converted to no class, needs authority unless it is the function's own storage.
struct CFlags { DMibActorPhaseFlag(Destroy) bool m_bDone = false; };
struct CHolders : CPhaseActor
{
	CState mp_State;
	CState *mp_pState = nullptr;
	CFlags mp_Flags;

	void f_Assign() { mp_State = CState(); } // W
	// CHECK: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void f_Move() { CState Taken = fg_Move(mp_State); (void)Taken; } // W
	// CHECK: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out here without
	void f_Delete() { delete mp_pState; } // W
	// CHECK: :[[@LINE-1]]:20: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by delete here without
	void f_Bytes() { auto *p = (char *)&mp_State; (void)p; } // W
	// CHECK: :[[@LINE-1]]:29: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without
	void f_Flag() { mp_Flags = CFlags(); } // W: a flag holder overwritten (and the flag rule's own report)
	// CHECK: :[[@LINE-1]]:18: warning: 'm_bDone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags)
	// CHECK: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDone'
	DMibActorPhase(Destroy) void fp_Assign() { mp_State = CState(); } // C: in the phase, on its own object
	void f_Own() { CState Local; Local = CState(); CState Other = fg_Move(Local); (void)Other; } // C: its own storage
};

// Owner: one entry removed by the key the function made fresh for the collection and added it by, unchanged since; a
// key that crosses a boundary is declared DMibActorEntryKey. DMibActorEntryCleared: the pointer is set to null on every
// way to a removal with nothing that can set it again between, or on every way from it before anything can read it.
struct COwner : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) NMib::NContainer::TCMap<NMib::NStr::CStr, int> mp_Downloads;
	DMibActorEntryKey(mp_Downloads) NMib::NStr::CStr mp_KeptKey;
	NMib::NContainer::TCMap<int, CEntry> mp_Listen;
	DMibActorEntryCleared(mp_Listen) CEntry *mp_pPrimary = nullptr;
	TCFunction<void ()> mp_fLater;

	void f_O1() { auto Key = fg_RandomID(mp_Downloads); mp_Downloads[Key] = 1; auto Copy = Key; mp_Downloads.f_Remove(Copy); } // C
	void f_O2(NMib::NStr::CStr const &_Key) { mp_Downloads.f_Remove(_Key); } // W: a key it didn't make
	// CHECK: :[[@LINE-1]]:44: warning: 'mp_Downloads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by
	void f_O3() { auto Key = fg_RandomID(mp_Downloads); mp_Downloads[Key] = 1; mp_fLater = [this, Key] { mp_Downloads.f_Remove(Key); }; } // W
	// CHECK: :[[@LINE-1]]:103: warning: 'mp_Downloads' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured
	void f_O4() { mp_Downloads.f_Remove(mp_KeptKey); } // C: the member is declared the owned key
	void f_C1(int _Key) { mp_pPrimary = nullptr; mp_Listen.f_Remove(_Key); } // C: cleared before it
	void f_C2(int _Key) { mp_Listen.f_Remove(_Key); (void)_Key; mp_pPrimary = nullptr; } // C: cleared after it, nothing between reads it
	void f_C3(int _Key) { mp_Listen.f_Remove(_Key); fg_Other(); mp_pPrimary = nullptr; } // W: a call between can read it
	// CHECK: :[[@LINE-1]]:24: warning: 'mp_Listen' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_C4(int _Key, bool _b) { mp_Listen.f_Remove(_Key); if (_b) mp_pPrimary = nullptr; } // W: not on every way
	// CHECK: :[[@LINE-1]]:33: warning: 'mp_Listen' loses an entry here, but 'mp_pPrimary', {{.*}} (names rule N4)
	void f_C5(int _Key) { mp_Listen.f_Remove(_Key); if (mp_pPrimary) mp_pPrimary = nullptr; } // C: null on the other way
	void f_C6(int _Key) { mp_pPrimary = nullptr; fg_Other(); mp_Listen.f_Remove(_Key); } // W: a call between can set it again
	// CHECK: :[[@LINE-1]]:59: warning: 'mp_Listen' loses an entry here, but 'mp_pPrimary', {{.*}} (names rule N4)
};
