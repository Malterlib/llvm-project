// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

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
	DMibActorPhase(Destroy) void fp_1() { fs_Reference(mp_M); } // W [5.2.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:53: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Reference', whose paramete{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:53: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Reference', whose paramete{{.*}}
	DMibActorPhase(Destroy) void fp_2() { fs_Pointer(&mp_M); } // W [5.2.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Pointer', whose parameter {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Pointer', whose parameter {{.*}}
	DMibActorPhase(Destroy) void fp_3() { fs_Iterator(mp_M.f_GetIterator()); } // W [5.2.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it D{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it D{{.*}}
	DMibActorPhase(Destroy) void fp_4() { fp_Member(mp_M); } // W [5.2.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:50: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fp_Member', whose parameter '{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:50: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fp_Member', whose parameter '{{.*}}
	DMibActorPhase(Destroy) void fp_5() { fg_Clear(mp_M); } // W [5.2.5] a free one
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Clear', whose parameter '_{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Clear', whose parameter '_{{.*}}
	DMibActorPhase(Destroy) void fp_6() { fs_Reference(mp_State.m_Items); } // W [5.2.5]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:53: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Reference', whose param{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:53: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Reference', whose param{{.*}}
	DMibActorPhase(Destroy) void fp_7() { auto &r = mp_M; fs_Reference(r); } // W [5.2.5] through a local
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Reference', whose paramete{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Reference', whose paramete{{.*}}
	DMibActorPhase(Destroy) void fp_8() { fp_Generic(mp_M); } // W [5.2.5] a forwarding reference is a parameter like any other
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:51: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fp_Generic', whose parameter {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:51: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fp_Generic', whose parameter {{.*}}
	~CApp() { fs_Reference(mp_M); } // W [5.2.5] in the destructor too
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:12: warning: 'fs_Reference' runs only in the Destroy phase of the actor, but is used here in '~CApp', which can run outside of it; use it only from a fun{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:25: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Reference', whose paramete{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:12: warning: 'fs_Reference' runs only in the Destroy phase of the actor, but is used here in '~CApp', which can run outside of it; use it only from a fun{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:25: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fs_Reference', whose paramete{{.*}}
	DMibActorPhase(Destroy) void fp_11() { fs_Declared(mp_M); fp_MemberDeclared(mp_M); fg_ClearDeclared(mp_M); } // C [5.2.5]
	DMibActorPhase(Destroy) void fp_12() { fs_Const(mp_M); } // C [5.1.8] a const view
	DMibActorPhase(Destroy) void fp_13() { fs_State(mp_State); } // C [5.2.6] a holder keeps its member's annotation
};
