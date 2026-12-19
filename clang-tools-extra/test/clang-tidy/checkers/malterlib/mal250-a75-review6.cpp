// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 75 item 2: the sixth review's misses, each at its general fact (reviews/code-review-phase-rows-6).
// A1: the move and forward lists' built-in entries are qualified, the standard's and the framework's real functions
//   (`::std::move`, `::NMib::fg_Move`, `::std::forward`, `::NMib::fg_Forward`); the phase rows match each entry as
//   written: a bare entry of a configuration (the lit options' `fg_Move`, as Malterlib's) names every function of
//   that name (its trust). Without it a user's function named so is a function given the holder by reference, which
//   keeps its member's annotation (C either way).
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
	template <typename t_CType> t_CType &&fg_Move(t_CType &_Value) { _Value = t_CType{}; return static_cast<t_CType &&>(_Value); } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
}
template <typename t_CPointer> void fg_ResetPointee(t_CPointer &_pPointer) { *_pPointer = {}; } // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
template <typename t_CPointer> int fg_ReadPointee(t_CPointer const &_pPointer) { return (*_pPointer).m_Items.f_FindEqual(1) != nullptr; }
struct CResets { template <typename t_CValue> CResets(t_CValue *_pValue) { *_pValue = t_CValue{}; } }; // W in the instantiation given a holder (f_NS9c) [impl85 R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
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
	void f_NA1() { (void)NMine::fg_Move(mp_State); } // C (a holder handed on keeps its annotation) [switch R1: a holder handed on keeps its annotation]
	void f_NA1b() { (void)NMib::fg_Move(mp_State); } // C (the framework's: the list's, its result followed)
	// A2
	void f_NA2() { fg_ResetPointee(mp_pAuto); } // C (generic code given the owner reaches what it refers to) [switch R1: a holder handed on keeps its annotation]
	void f_NA2b() { (void)fg_ReadPointee(mp_pAuto); } // C (a const view)
	void f_NA2c() { mp_pAuto = nullptr; } // C (replacing the owner itself ends nothing)
	void f_NA2d() { TCAutoClearPtr<CState> pLocal; pLocal = &mp_State; fg_ResetPointee(pLocal); } // C (S17: a local owner of the pointer kind) [switch R1: a holder handed on keeps its annotation]
	// A3
	void f_NA3() { TCSharedPointer<CState> pLocal(new CState); fg_Fill(pLocal); pLocal->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_NA3b() { TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); } // W (its own) [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_NA3c() { TCSharedPointer<CState> pLocal(new CState); pLocal->m_Items.f_Clear(); fg_Fill(pLocal); } // W (the fill comes after the use) [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// A4
	void f_NA4() { fg_TakeDerived(static_cast<CMapDerived &>(mp_Items)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeDerived', whose parameter '_Map', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_NA4b() { fg_ReadDerived(static_cast<CMapDerived const &>(mp_Items)); } // C (a const view)
	// S9
	void f_NS9() { alignas(CResets) unsigned char Buffer[sizeof(CResets)]; std::construct_at(reinterpret_cast<CResets *>(Buffer), &mp_State); } // C at the call [impl85 R3 section 6: a holder given by pointer is free, what the receiver does is judged where it is written: CResets's constructor, which this unit makes only for f_NS9c (std::construct_at has no body here); W before]
	void f_NS9b() { alignas(CReads) unsigned char Buffer[sizeof(CReads)]; std::construct_at(reinterpret_cast<CReads *>(Buffer), &mp_State); } // C
	void f_NS9c() { CResets Direct(&mp_State); (void)Direct; } // C at the call: the assignment is reported in CResets's constructor (its line)
};
