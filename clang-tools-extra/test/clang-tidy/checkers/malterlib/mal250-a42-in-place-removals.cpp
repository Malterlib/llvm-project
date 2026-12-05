// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 42, fix list 11 item 4 (reviews/audit-sixth-1, its b1.cpp and b2.cpp): the credit of
// DMibRunsGivenFunctionInPlace (a closure written at an argument bound to a parameter declared so is judged as called in
// place) is not given when something in the calling function or the closure can remove from the Member: the calling
// function is one where the phase rule allows removals; the callee is a non-const member function of the Member, or
// is given the Member by a reference to non-const; the calling function or the closure calls a non-const member
// function of the Member other than a lookup giving an entry. A helper of the actor that removes (f_HelperClosure,
// f_HelperBefore) is not seen: the shared gap of the plain twin (f_HelperPlain), as before. // W wrong, // C correct.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
namespace NB2
{
	struct CE { int m_V = 0; };
	template <typename t_CValue>
	struct TCList
	{
		using value_type = t_CValue;
		t_CValue *f_Find(int _Key) { return fg_ModelResult<t_CValue *>(*this); }
		bool f_Remove(int _Key);
		void f_Clear();
		void f_Compact();
		template <typename F> void f_ForEachThenDrop(DMibRunsGivenFunctionInPlace F &&_f);
		template <typename F> void f_ExtractAll(DMibRunsGivenFunctionInPlace F &&_f);
		CE *mp_pFirst = nullptr;
	};
	template <typename F> bool fg_Visit(int _X, DMibRunsGivenFunctionInPlace F &&_f) { if (_X) _f(_X); return _X != 0; }
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCList<CE> mp_List;
		DMibActorEntriesOf(mp_List) CE *mp_pCurrent = nullptr;
		void fp_RemoveAll();
		void f_HelperPlain(int _Key) { CE *p = mp_List.f_Find(_Key); fp_RemoveAll(); mp_pCurrent = p; } // W (the shared gap, plain form)
		void f_HelperClosure(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { fp_RemoveAll(); mp_pCurrent = p; }); } // W (not seen: a helper of the actor)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:122: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		void f_HelperBefore(int _Key) { CE *p = mp_List.f_Find(_Key); fp_RemoveAll(); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W (not seen: a helper of the actor)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:121: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		void f_CompactPlain(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_Compact(); mp_pCurrent = p; } // W? (the shared gap, plain form)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:65: warning: 'mp_List' is given away here, to 'f_Compact', where the chec{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:65: warning: 'mp_List' is given away here, to 'f_Compact', where the chec{{.*}}
		void f_CompactClosure(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.f_Compact(); mp_pCurrent = p; }); } // W?
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:93: warning: 'mp_List' is given away here, to 'f_Compact', where the chec{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:93: warning: 'mp_List' is given away here, to 'f_Compact', where the chec{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:128: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-4]]:128: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		void f_MemberVisitor(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_ForEachThenDrop([&](CE &) { mp_pCurrent = p; }); } // W? (the callee is the Member's own)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:66: warning: 'mp_List' is given away here, to 'f_ForEachThenDrop<{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:66: warning: 'mp_List' is given away here, to 'f_ForEachThenDrop<{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:118: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-4]]:118: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		void f_ExtractAllPlain(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_ExtractAll([](CE &) {}); mp_pCurrent = p; } // W (and a phase report)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:68: warning: 'mp_List' is declared to lose entries only in Destroy, but is changed here in 'f_ExtractAl{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:68: warning: 'mp_List' is declared to lose entries only in Destroy, but is changed here in 'f_ExtractAl{{.*}}
		void f_ExtractAllClosure(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_ExtractAll([&](CE &) { mp_pCurrent = p; }); } // W (and a phase report)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:70: warning: 'mp_List' is declared to lose entries only in Destroy, but is changed here in 'f_ExtractAl{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:117: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:70: warning: 'mp_List' is declared to lose entries only in Destroy, but is changed here in 'f_ExtractAl{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-4]]:117: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		DMibActorPhase(Destroy) void f_ExtractAllDestroy(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_ExtractAll([&](CE &) { mp_pCurrent = p; }); } // W (the shared gap)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:141: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:141: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		void f_Control(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:100: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		DMibActorPhase(Destroy) void f_ControlDestroy(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // C (not credited in a removal phase: reported by the letter)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:131: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:131: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		void f_RemovedInClosure(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.f_Remove(_Key); mp_pCurrent = p; }); } // W (and a phase report)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:95: warning: 'mp_List' is declared to lose entries only in Destroy, but is changed here in 'f_RemovedIn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:133: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:95: warning: 'mp_List' is declared to lose entries only in Destroy, but is changed here in 'f_RemovedIn{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-4]]:133: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		DMibActorPhase(Destroy) void f_RemovedInClosureDestroy(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(_Key, [&](int) { mp_List.f_Remove(_Key); mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:164: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:164: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		DMibActorPhase(Destroy) void f_RemovedBeforeDestroy(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_Clear(); fg_Visit(_Key, [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:156: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:156: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		DMibActorPhase(Destroy) void f_RemovedArgDestroy(int _Key) { CE *p = mp_List.f_Find(_Key); fg_Visit(mp_List.f_Remove(_Key), [&](int) { mp_pCurrent = p; }); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:152: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:152: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_List' (DMibActorEntriesOf), but what{{.*}}
		DMibActorPhase(Destroy) void f_RemovedPlainDestroy(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_Clear(); mp_pCurrent = p; } // W (the shared gap, no closure)
		DMibActorPhase(Destroy) void f_ExtractAllDestroyPlain(int _Key) { CE *p = mp_List.f_Find(_Key); mp_List.f_ExtractAll([](CE &) {}); mp_pCurrent = p; } // W (the shared gap, plain)
	};
}
