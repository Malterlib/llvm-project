// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: reasons}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The phase rows' silent outcomes by construction. Every judgement that ends without a report
// passes a reason of the closed list ESilent, each with its proof obligation (SOLVER.md §9l, THE SILENT OUTCOMES);
// DebugPhaseRows `reasons` lists each: `silent-reason FILE:LINE:COL REASON bBLOCK.INDEX ROOT`.
// Each pair: a function clean by the reason named (C), and the same shape with the obligation failing, reported (W).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using NMib::NStorage::TCSharedPointer;
using CMap = TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
void fg_Read(CMap const &_Map);
void fg_Write(CMap &_Map);
void fg_Fill(TCSharedPointer<CState> &_pOut);
template <typename t_CHolder> void fg_ResetHolder(t_CHolder &_Holder) { _Holder = t_CHolder{}; }
void fg_TakeState(CState &_State);
CMap *g_pKept = nullptr;

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	CState mp_State;

	// MadeHere / the same in a function outside the phases.
	CApp() { mp_Items.f_Clear(); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} MadeHere {{.*}}
	void f_MadeHereW() { mp_Items.f_Clear(); }
// CHECK-DAG: a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_MadeHereW'
	// ConstView / a changeable view given.
	void f_ConstView() { fg_Read(mp_Items); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} ConstView {{.*}}
	void f_ConstViewW() { fg_Write(mp_Items); }
// CHECK-DAG: a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is given here by non-const reference or pointer to 'fg_Write', which may remove from it; it is decl
	// ListsHarmless / a removal by the lists.
	void f_Lists() { (void)mp_Items.f_FindEqual(1); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} ListsHarmless {{.*}}
	void f_ListsW() { mp_Items.f_Remove(1); }
// CHECK-DAG: a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_ListsW'
	// GivesBack (the framework's move) / the moved result bound: moved from.
	void f_GivesBack() { (void)NMib::fg_Move(mp_Items); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} GivesBack {{.*}}
	void f_GivesBackW() { CMap Taken(NMib::fg_Move(mp_Items)); (void)Taken; }
// CHECK-DAG: a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is declared to lose entries only in Destroy, but is changed here in 'f_GivesBackW'
	// OwnLocalCopy (a local copy by value) / the member itself.
	void f_OwnLocal() { CState Copy = mp_State; Copy.m_Items.f_Clear(); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} OwnLocalCopy {{.*}}
	void f_OwnLocalW() { CState &Alias = mp_State; Alias.m_Items.f_Clear(); }
// CHECK-DAG: a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but is changed here in 'f_OwnLocalW'
	// OwnLocalCopy through an owner made new and never filled / filled before the use (A3).
	void f_OwnNew() { TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} OwnLocalCopy {{.*}}
	void f_OwnNewW() { TCSharedPointer<CState> pLocal(new CState); fg_Fill(pLocal); pLocal->m_Items.f_Clear(); }
// CHECK-DAG: a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is declared to lose entries only in Destroy, but is changed here in 'f_OwnNewW'
	// InItsPhase / outside it (f_MadeHereW above).
	DMibActorPhase(Destroy) void f_InItsPhase() { mp_Items.f_Clear(); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} InItsPhase {{.*}}
	// InItsPhaseOnParameter: a static function of the phases on its actor parameter, the own object by its verified
	// calls (T9).
	DMibActorPhase(Destroy) static void fs_InItsPhase(CApp &_App) { _App.mp_Items.f_Clear(); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} InItsPhaseOnParameter {{.*}}
	// StoreFollowed (a local pointer) / kept in a global.
	void f_StoreFollowed() { CMap *pItems = &mp_Items; (void)pItems; }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} StoreFollowed {{.*}}
	void f_StoreFollowedW() { g_pKept = &mp_Items; }
// CHECK-DAG: a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}}: warning: 'mp_Items' is kept here in memory that outlives 'f_StoreFollowedW', through which it can lose entries later; i
	// NotGenericCallee (a callee taking another class) / generic code given the holder.
	void f_NotGeneric() { fg_TakeState(mp_State); }
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}} NotGenericCallee {{.*}}
	void f_NotGenericW() { fg_ResetHolder(mp_State); }
// CHECK-DAG: a75-silent-reasons.cpp:[[@LINE-1]]:{{[0-9]+}}: warning: 'm_Items' is given here by non-const reference or pointer to 'fg_ResetHolder<CState>', which may remove from i
};
// GenericBody: generic code given the holder, exempt in its body (its user's call, f_NotGenericW, is judged).
// CHECK-DAG: silent-reason {{.*}}a75-silent-reasons.cpp:15:{{[0-9]+}} GenericBody {{.*}}fg_ResetHolder
