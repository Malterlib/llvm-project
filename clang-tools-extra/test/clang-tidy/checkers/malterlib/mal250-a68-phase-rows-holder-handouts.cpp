// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 68 item 4 (the phase rows; Assignment 67's A2 justified): a holder's address kept in memory or returned
// changeable is a hand-out where the root itself names the holder. Each exclusion with both sides: (1) not through a
// pointer loaded from memory (judged where that address was kept), but a pointer parameter's pointee and what an owner of
// OwnerTypes owns are named; (2) not an entry of a followed collection (the stated limits); (3) an annotated source has
// no exclusion of its own; (4) not an actor (no holder by the definition); (5) of a return, not the object the function
// was called on (its caller's). The object of a virtual call is judged at depth 0 only: what it holds was kept by a
// judged store. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CState
{
	DMibActorEntries(Destroy) CMap m_Items;
	CState &f_Self() { return *this; } // C (5: the object it was called on)
	CState *f_SelfPtr() { return this; } // C (5)
};
CState *fg_Bodiless();
struct CApp;
CState *g_pKept = nullptr;
CApp *g_pKeptApp = nullptr;
struct CApp : CPhaseActor
{
	CState mp_State;
	CState *mp_pRegistered = nullptr;
	NMib::NStorage::TCSharedPointer<CState> mp_pOwned;
	DMibActorEntries(Destroy) TCMap<int, CState> mp_States;
	void f_N1() { g_pKept = &mp_State; } // W (named)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_Items' is kept here in memory that outlives 'f_N1', throu{{.*}}
	void f_N2() { g_pKept = mp_pRegistered; } // C (1: loaded; judged where its address was kept)
	void f_N3(CState *_pState) { g_pKept = _pState; } // W (1: a pointer parameter's pointee)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is kept here in memory that outlives 'f_N3', throu{{.*}}
	void f_N4() { g_pKept = mp_pOwned.f_Get(); } // W (1: what an owner owns)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_Items' is kept here in memory that outlives 'f_N4', throu{{.*}}
	void f_N5() { g_pKept = &*mp_pOwned; } // W (1)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_Items' is kept here in memory that outlives 'f_N5', throu{{.*}}
	void f_E1() { g_pKept = &mp_States[1]; } // C (2: an entry)
	void f_S1() { g_pKept = fg_Bodiless(); } // C (what a function without a body gives is no place here)
	void f_A1() { g_pKeptApp = this; } // C (4: an actor)
	CState &f_R1() { return mp_State; } // W (5: a member, not the object)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is returned here by non-const reference or pointer{{.*}}
	CState *f_R2() { return &mp_State; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is returned here by non-const reference or pointer{{.*}}
	CState &f_R3() { return mp_State.f_Self(); } // W (5: the caller's own object returned on)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is returned here by non-const reference or pointer{{.*}}
};
// The object of a virtual call: at depth 0 only.
struct CSub { virtual void f_Do() = 0; virtual void f_Take(CState &_State) = 0; CState *m_pState = nullptr; };
struct CVirtualHolder { DMibActorEntries(Destroy) CMap m_Items; virtual void f_Do(); };
struct CApp2 : CPhaseActor
{
	CState mp_State;
	CSub *mp_pSub = nullptr;
	CVirtualHolder mp_Holder;
	void f_V1() { mp_pSub->m_pState = &mp_State; } // W (kept: the store is the hand-out)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_Items' is kept here in memory that outlives 'f_V1', throu{{.*}}
	void f_V2() { mp_pSub->f_Do(); } // C (what the object holds was kept by a judged store)
	void f_V3() { mp_pSub->f_Take(mp_State); } // W (an argument of a virtual call)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is given away here, to 'f_Take', where the check c{{.*}}
	void f_V4(CVirtualHolder &_Holder) { _Holder.f_Do(); } // W (a holder itself the object of a virtual call)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_V5(CVirtualHolder *_pHolder) { _pHolder->f_Do(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_V6() { mp_Holder.f_Do(); } // C here (its dynamic class known: no virtual call; a holder's function without a body by holderReplacingNames only, the owner's C3)
};
