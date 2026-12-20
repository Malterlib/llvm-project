// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A container made with a holder's class (a vector, a map, a bag of holders) is itself a holder (section 6: "as a template
// argument of a class template made with it"). Its removing functions (a name of RemovingMethods, also where the lists
// say a buffer owner moves its elements), its assignment and its move out are holder events at the call, whoever wrote the
// container's operators: their body is the container's own code (D7), judged at the call. A function that only adds
// (relocating the holders), a const one, a container of what isn't a holder, a pointer that isn't an owner and the
// phases' own object are clean. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
struct CH
{
	DMibActorEntries(Destroy) CMap m_M;
};
namespace NHolders
{
template <typename t_CData>
struct TCVector
{
	TCVector();
	TCVector(TCVector &&_Other);
	TCVector(TCVector const &_Other);
	~TCVector();
	TCVector &operator = (TCVector &&_Other);
	TCVector &operator = (TCVector const &_Other);
	t_CData &f_Insert(t_CData const &_Data);
	void f_Remove(int _Index);
	void f_Clear();
	void f_SetLen(int _Len);
	int f_GetLen() const;
	TCVector &operator += (TCVector const &_Other);
};
template <typename t_CData>
struct TCBag
{
	TCBag();
	TCBag(TCBag &&_Other);
	~TCBag();
	TCBag &operator = (TCBag &&_Other);
	void f_Push(t_CData const &_Data);
	t_CData *mp_pData = nullptr;
};
template <typename t_CType>
struct TCPointer
{
	t_CType *m_pObject = nullptr;
	TCPointer &operator = (t_CType *_pObject);
};
// Pointer classes of OwnerTypes that own nothing (the kinds pointer and weak): clearing, resetting or replacing them ends
// no holder.
template <typename t_CType>
struct TCAutoClearPtr
{
	t_CType *m_pObject = nullptr;
	TCAutoClearPtr &operator = (decltype(nullptr));
	void f_Clear();
	void f_Reset();
};
template <typename t_CType>
struct TCWeakPointer
{
	t_CType *m_pObject = nullptr;
	void f_Clear();
	void f_Reset();
};
template <typename t_CType>
t_CType &&fg_Move(t_CType &_Value);
}
struct CApp : NMib::NConcurrency::CActor
{
	NHolders::TCVector<CH> mp_HV;
	NHolders::TCVector<int> mp_V;
	NMib::NContainer::TCMap<int, CH> mp_HM;
	NHolders::TCBag<CH> mp_HU;
	NHolders::TCPointer<CH> mp_pH;
	NHolders::TCAutoClearPtr<CH> mp_pAuto;
	NHolders::TCWeakPointer<CH> mp_pWeak;

	void f_Remove() { mp_HV.f_Remove(0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
	void f_Clear() { mp_HV.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
	void f_SetLen() { mp_HV.f_SetLen(4); } // W: a removing name: it can shrink
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
	void f_Assign() { mp_HV = {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void f_MoveOut() { auto Taken = NHolders::fg_Move(mp_HV); (void)Taken; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
	void f_MapAssign() { mp_HM = {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void f_MapRemove() { mp_HM.f_Remove(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
	void f_BagAssign() { mp_HU = {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void f_Insert() { (void)mp_HV.f_Insert(CH{}); } // C: relocates the holders, removes none
	void f_Append() { mp_HV += NHolders::TCVector<CH>(); } // C
	void f_Length() { (void)mp_HV.f_GetLen(); } // C
	void f_Plain() { mp_V.f_Clear(); mp_V = {}; } // C: not a container of holders
	void f_Pointer() { mp_pH = nullptr; } // C: a pointer that isn't an owner: replacing it ends nothing
	void f_AutoClear() { mp_pAuto.f_Clear(); mp_pAuto.f_Reset(); mp_pAuto = nullptr; } // C: a pointer of OwnerTypes pointer owns nothing
	void f_WeakClear() { mp_pWeak.f_Clear(); mp_pWeak.f_Reset(); } // C: a weak pointer owns nothing
	DMibActorPhase(Destroy) void fp_InPhase()
	{
		mp_HV.f_Clear(); // C
		mp_HV = {}; // C
		mp_HM.f_Remove(1); // C
		mp_HU = {}; // C
	}
};
