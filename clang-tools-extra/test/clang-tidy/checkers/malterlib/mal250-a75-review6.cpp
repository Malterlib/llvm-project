// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=,QUALIFIED -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union, MoveFunctions: '-fg_Move', ForwardFunctions: '-fg_Forward'}}" -- -I %S/Inputs

// Assignment 75 item 2: the sixth review's misses, each at its general fact (reviews/code-review-phase-rows-6).
// A1: the move and forward lists' built-in entries are qualified, the standard's and the framework's real functions
//   (`::std::move`, `::NMib::fg_Move`, `::std::forward`, `::NMib::fg_Forward`); the phase rows match each entry as
//   written: a bare entry of a configuration (the lit options' `fg_Move`, as Malterlib's) names every function of
//   that name (its trust: NA1 C in the first run); without it (QUALIFIED) a user's function named so is generic code
//   given the holder (W), the framework's is the list's (C).
// A2: what an owner of any kind refers to is what the view relation and the generic caller side reach through it;
//   "holds nothing" (the weak and `pointer` kinds) is of ending or replacing the owner itself.
// A3: the new-object proof of a frame owner holds at the use: no write of it (a call given it by a changeable
//   reference) reaches the use but its making.
// A4: a place that IS the collection is judged whatever class the instruction takes it as.
// S9: a placement function's other arguments are the construction it makes.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using NMib::NStorage::TCSharedPointer;
using CMap = TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
template <typename t_CType> struct TCAutoClearPtr { t_CType *m_pObject = nullptr; t_CType *operator -> () const; t_CType &operator * () const; TCAutoClearPtr &operator = (t_CType *_pObject); };
namespace std { template <typename t_CType, typename ...tp_CArgs> t_CType *construct_at(t_CType *_pObject, tp_CArgs &&...p_Args); }
namespace NMine
{
	// A user's function named like the framework's move that replaces what it is given.
	template <typename t_CType> t_CType &&fg_Move(t_CType &_Value) { _Value = t_CType{}; return static_cast<t_CType &&>(_Value); }
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
}
template <typename t_CPointer> void fg_ResetPointee(t_CPointer &_pPointer) { *_pPointer = {}; }
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
template <typename t_CPointer> int fg_ReadPointee(t_CPointer const &_pPointer) { return (*_pPointer).m_Items.f_FindEqual(1) != nullptr; }
struct CResets { template <typename t_CValue> CResets(t_CValue *_pValue) { *_pValue = t_CValue{}; } };
struct CReads { template <typename t_CValue> CReads(t_CValue const *_pValue) { (void)_pValue->m_Items.f_FindEqual(1); } };
void fg_Fill(TCSharedPointer<CState> &_pOut);
struct CMapDerived : CMap { };
void fg_TakeDerived(CMapDerived &_Map);
void fg_ReadDerived(CMapDerived const &_Map);

struct CApp : CPhaseActor
{
	CState mp_State;
	TCAutoClearPtr<CState> mp_pAuto;
	DMibActorEntries(Destroy) CMap mp_Items;

	// A1
	void f_NA1() { (void)NMine::fg_Move(mp_State); } // C (the lit options' bare fg_Move: their trust) / W (QUALIFIED)
// CHECK-MESSAGES-QUALIFIED: :[[@LINE-1]]:23: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_NA1b() { (void)NMib::fg_Move(mp_State); } // C (the framework's: the list's, its result followed)
	// A2
	void f_NA2() { fg_ResetPointee(mp_pAuto); } // W (generic code given the owner reaches what it refers to)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_NA2b() { (void)fg_ReadPointee(mp_pAuto); } // C (a const view)
	void f_NA2c() { mp_pAuto = nullptr; } // C (replacing the owner itself ends nothing)
	void f_NA2d() { TCAutoClearPtr<CState> pLocal; pLocal = &mp_State; fg_ResetPointee(pLocal); } // W (S17: a local owner of the pointer kind)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	// A3
	void f_NA3() { TCSharedPointer<CState> pLocal(new CState); fg_Fill(pLocal); pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
	void f_NA3b() { TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); } // C (its own)
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
	void f_NA3c() { TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); fg_Fill(pLocal); } // C (the fill comes after the use)
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_Items' is declared to lose entries only in Destroy, but {{.*}}
	// A4
	void f_NA4() { fg_TakeDerived(static_cast<CMapDerived &>(mp_Items)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
	void f_NA4b() { fg_ReadDerived(static_cast<CMapDerived const &>(mp_Items)); } // C (a const view)
	// S9
	void f_NS9() { alignas(CResets) unsigned char Buffer[sizeof(CResets)]; std::construct_at(reinterpret_cast<CResets *>(Buffer), &mp_State); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_Items' is given here by non-const reference or pointer to{{.*}}
	void f_NS9b() { alignas(CReads) unsigned char Buffer[sizeof(CReads)]; std::construct_at(reinterpret_cast<CReads *>(Buffer), &mp_State); } // C
};
