// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// Pairs of shapes the earlier implementation kept silent by a named reason (C) and reported when the reason's
// obligation failed (W), each judged by the local rule.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using NMib::NStorage::TCSharedPointer;
using CMap = TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
void fg_Read(CMap const &_Map);
void fg_Write(CMap &_Map);
void fg_Fill(TCSharedPointer<CState> &_pOut);
template <typename t_CHolder> void fg_ResetHolder(t_CHolder &_Holder) { _Holder = t_CHolder{}; } // W [switch R3 section 6 / D7]
// CHECK: :[[@LINE-1]]:73: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
void fg_TakeState(CState &_State);
CMap *g_pKept = nullptr;

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	CState mp_State;

	// MadeHere / the same in a function outside the phases.
	CApp() { mp_Items.f_Clear(); }
	void f_MadeHereW() { mp_Items.f_Clear(); }
	// ConstView / a changeable view given.
	void f_ConstView() { fg_Read(mp_Items); }
	void f_ConstViewW() { fg_Write(mp_Items); }
// CHECK: :[[@LINE-1]]:33: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Write', whose parameter '_Map', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	// ListsHarmless / a removal by the lists.
	void f_Lists() { (void)mp_Items.f_FindEqual(1); }
	void f_ListsW() { mp_Items.f_Remove(1); }
	// GivesBack (the framework's move) / the moved result bound: moved from.
	void f_GivesBack() { (void)NMib::fg_Move(mp_Items); } // W [switch R3 D5]
	void f_GivesBackW() { CMap Taken(NMib::fg_Move(mp_Items)); (void)Taken; }
	// OwnLocalCopy (a local copy by value) / the member itself.
	void f_OwnLocal() { CState Copy = mp_State; Copy.m_Items.f_Clear(); }
	void f_OwnLocalW() { CState &Alias = mp_State; Alias.m_Items.f_Clear(); }
	// OwnLocalCopy through an owner made new and never filled / filled before the use (A3).
	void f_OwnNew() { TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); }
// CHECK: :[[@LINE-1]]:64: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_OwnNewW() { TCSharedPointer<CState> pLocal(new CState); fg_Fill(pLocal); pLocal->m_Items.f_Clear(); } // C [switch R1: a holder handed on keeps its annotation]
	// InItsPhase / outside it (f_MadeHereW above).
	DMibActorPhase(Destroy) void f_InItsPhase() { mp_Items.f_Clear(); }
	// InItsPhaseOnParameter: a static function of the phases on its actor parameter, the own object by its verified
	// calls (T9).
	DMibActorPhase(Destroy) static void fs_InItsPhase(CApp &_App) { _App.mp_Items.f_Clear(); }
	// StoreFollowed (a local pointer) / kept in a global.
	void f_StoreFollowed() { CMap *pItems = &mp_Items; (void)pItems; }
	void f_StoreFollowedW() { g_pKept = &mp_Items; }
// CHECK: :[[@LINE-1]]:39: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is bound here to 'g_pKept', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	// NotGenericCallee (a callee taking another class) / generic code given the holder.
	void f_NotGeneric() { fg_TakeState(mp_State); }
	void f_NotGenericW() { fg_ResetHolder(mp_State); }
};
// GenericBody: generic code given the holder, exempt in its body (its user's call, f_NotGenericW, is judged).
