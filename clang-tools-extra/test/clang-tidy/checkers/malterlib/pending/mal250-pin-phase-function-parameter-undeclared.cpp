// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// Giving a collection to a parameter of a PHASE function that doesn't carry DMibActorEntries is still a lost annotation: that
// the function runs in the phase settles its authority, not the boundary. A silent miss without it: what the function does with
// an undeclared parameter isn't judged.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
DMibActorPhase(Destroy) void fg_Clear(CMap &_Map);
DMibActorPhase(Destroy) void fg_ClearDeclared(DMibActorEntries(Destroy) CMap &_Map);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CState mp_State;
	DMibActorPhase(Destroy) static void fs_Reference(CMap &_Map) { _Map.f_Clear(); }
	DMibActorPhase(Destroy) static void fs_Pointer(CMap *_pMap) { _pMap->f_Clear(); }
	DMibActorPhase(Destroy) static void fs_Iterator(CMap::CIterator _It) { _It.f_Remove(); }
	DMibActorPhase(Destroy) static void fs_Const(CMap const &_Map);
	DMibActorPhase(Destroy) static void fs_Declared(DMibActorEntries(Destroy) CMap &_Map) { _Map.f_Clear(); }
	DMibActorPhase(Destroy) static void fs_State(CState &_State) { _State.m_Items.f_Clear(); }
	DMibActorPhase(Destroy) void fp_Member(CMap &_Map) { _Map.f_Clear(); }
	DMibActorPhase(Destroy) void fp_MemberDeclared(DMibActorEntries(Destroy) CMap &_Map) { _Map.f_Clear(); }
	template <typename tf_CMap> DMibActorPhase(Destroy) void fp_Generic(tf_CMap &&_Map) { _Map.f_Clear(); }
	DMibActorPhase(Destroy) void fp_14() { fs_Reference(fg_Unannotated(mp_M)); } // C [5.2.8] the drop
};
