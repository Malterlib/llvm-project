// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 72 (the phase rows; the fifth review): the silent verdict needs a positive proof. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using NMib::NStorage::TCSharedPointer;
using CMap = TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
namespace NMib
{
	template <typename t_CType>
	NStorage::TCSharedPointer<t_CType> fg_Construct();
}
template <typename t_CValue>
void fg_Reset(t_CValue &_Value) { _Value = t_CValue{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
void fg_Fill(TCSharedPointer<CState> &_pOut);

// NA1: only an owner made from a new object (a `new`, a call of ConstructionFunctions) owns its own; one set by a
// call's result, filled through an out-parameter or given as a by-value parameter can't be told: it may refer to the
// actor's own state, a removal through it is reported.
namespace NA1
{
	struct CApp : CPhaseActor
	{
		TCSharedPointer<CState> mp_pState;
		TCSharedPointer<CState> fp_GetBodiless() const;
		void f_O1() { auto pLocal = fp_GetBodiless(); pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_O2() { TCSharedPointer<CState> pLocal; fg_Fill(pLocal); pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_O3(TCSharedPointer<CState> _pState) { _pState->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_O4() { auto pLocal = fp_GetBodiless(); pLocal->m_Items.f_Clear(); } // W (not known to be the own state)
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_O5() { TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); } // W (a new object) [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_O6() { TCSharedPointer<CState> pLocal = NMib::fg_Construct<CState>(); pLocal->m_Items.f_Clear(); } // C (a construction function)
		void f_O7() { TCSharedPointer<CState> pLocal(new CState); auto pCopy = pLocal; pCopy->m_Items.f_Clear(); } // W (a copy of a new one) [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};
}

// NA2: an entry's type is its element's for every reader: what an element of a container of owners owns is the
// actor's own holder (through the container and the owner: not by value).
namespace NA2
{
	struct CApp : CPhaseActor
	{
		TCVector<TCSharedPointer<CState>> mp_SharedVec;
		TCMap<int, TCSharedPointer<CState>> mp_SharedMap;
		void f_E1() { *mp_SharedVec[0] = {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		void f_E2() { fg_Reset(*mp_SharedVec[0]); } // C [switch R1: a holder handed on keeps its annotation]
		void f_E3() { fg_Reset(**mp_SharedMap.f_FindEqual(1)); } // C [switch R1: a holder handed on keeps its annotation]
		DMibActorPhase(Destroy) void f_E4() { *mp_SharedVec[0] = {}; } // W [impl85 R3 D5 / D13: operator []'s result by reference is any object, a shared pointer isn't a unique owner; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		void f_E5() { (void)mp_SharedVec[0]->m_Items; } // C
	};
}

// NA3: the lists decide what a listed container's function does to the container, nothing else: a holder given to
// its member template is given to generic code.
namespace NA3
{
	template <typename t_CValue>
	struct TCPool
	{
		void f_Clear();
		template <typename tf_COther>
		void f_ResetOther(tf_COther &_Other) { _Other = tf_COther{}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	};
	struct CE { int m_V = 0; };
	struct CApp : CPhaseActor
	{
		TCPool<CE> mp_Pool;
		CState mp_State;
		void f_T1() { mp_Pool.f_ResetOther(mp_State); } // C [switch R1: a holder handed on keeps its annotation]
		DMibActorPhase(Destroy) void f_T2() { mp_Pool.f_ResetOther(mp_State); } // C (in its phase)
		void f_T3() { mp_Pool.f_Clear(); } // C (the pool's own entries aren't followed)
	};
}

// NC2: an object outside the cell invariant (a virtual base, a union member, an anonymous struct) into which a
// summarized constructor stores a view of a followed place: refused for the phase rule and reported, never silently
// nothing; a copy assignment copies the cells; an array of such objects has element cells.
namespace NC2
{
	struct CApp;
	struct CVBase { CMap const *m_p = nullptr; };
	struct CRefVirtual : virtual CVBase { CRefVirtual(CApp const &_App); };
	struct CRefUnion { union { CMap const *m_p; void const *m_pAny; }; CRefUnion(CApp const &_App); CRefUnion(int _Value); };
	struct CRefPlain { CMap const *m_p = nullptr; CRefPlain() = default; CRefPlain(CApp const &_App); };
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Items;
		CMap mp_Other;
		void f_C1() { CRefVirtual Ref(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W (not analysed)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		void f_C2() { CRefUnion Ref(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W (not analysed)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		void f_C3() { CRefUnion Ref(1); (void)Ref; } // C (nothing followed stored)
		void f_C4() { CRefPlain Ref; Ref = CRefPlain(*this); const_cast<CMap *>(Ref.m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
		void f_C5() { CRefPlain Refs[2] = {CRefPlain(*this), CRefPlain(*this)}; const_cast<CMap *>(Refs[1].m_p)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	};
	CRefVirtual::CRefVirtual(CApp const &_App) { m_p = &_App.mp_Items; }
	CRefUnion::CRefUnion(CApp const &_App) : m_p(&_App.mp_Items) {}
	CRefUnion::CRefUnion(int _Value) : m_pAny(_Value ? nullptr : nullptr) {}
	CRefPlain::CRefPlain(CApp const &_App) : m_p(&_App.mp_Items) {}
}
