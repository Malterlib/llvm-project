// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A class that converts to the collection, or to what holds it, by a conversion function gives a call's result: any object, by
// the function's declaration. The function that gives the collection without declaring it loses the annotation in its body.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
void fg_ReadMap(CMap const &_Map);
struct CDeclared { DMibActorEntries(Destroy) operator CMap &() const; };
struct CPointer { DMibActorEntries(Destroy) operator CMap *() const; };
struct CToState { operator CState &() const; };
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CDeclared mp_Declared;
	CPointer mp_Pointer;
	CToState mp_ToState;
	operator CMap &() { return mp_M; } // W [5.4.9] the declaration is lost in the conversion function
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:29: warning: 'mp_M' is declared to lose entries only in Destroy, but it is returned here by 'operator NMib::NContainer::TCMap<int, int> &', which doesn't{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:29: warning: 'mp_M' is declared to lose entries only in Destroy, but it is returned here by 'operator NMib::NContainer::TCMap<int, int> &', which doesn't{{.*}}
	DMibActorEntries(Destroy) operator CMap *() { return &mp_M; } // C [5.4.9]
	void f_1() { static_cast<CMap &>(mp_Declared).f_Clear(); } // W [5.4.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'operator NMib::NContainer::TCMap<int, int> &' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'operator NMib::NContainer::TCMap<int, int> &' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
	void f_2() { CMap &r = mp_Declared; r.f_Clear(); } // W [5.4.9] implicit
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:38: warning: 'operator NMib::NContainer::TCMap<int, int> &' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:38: warning: 'operator NMib::NContainer::TCMap<int, int> &' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
	void f_3() { static_cast<CMap *>(mp_Pointer)->f_Remove(1); } // W [5.4.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'operator NMib::NContainer::TCMap<int, int> *' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'operator NMib::NContainer::TCMap<int, int> *' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here{{.*}}
	void f_4() { static_cast<CState &>(mp_ToState).m_Items.f_Clear(); } // W [5.4.9] a holder
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	void f_5() { static_cast<CMap *>(*this)->f_Clear(); } // W [5.4.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:15: warning: 'operator NMib::NContainer::TCMap<int, int> *' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:15: warning: 'operator NMib::NContainer::TCMap<int, int> *' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
	DMibActorPhase(Destroy) void fp_1() { static_cast<CMap &>(mp_Declared).f_Clear(); } // W [5.4.9] any object, in the phase too
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'operator NMib::NContainer::TCMap<int, int> &' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:40: warning: 'operator NMib::NContainer::TCMap<int, int> &' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
	DMibActorPhase(Destroy) void fp_2() { static_cast<CState &>(mp_ToState).m_Items.f_Clear(); } // W [5.4.9]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases{{.*}}
	DMibActorPhase(Destroy) void fp_3() { static_cast<CMap *>(*this)->f_Clear(); } // W [5.4.9] a call's result, whatever the body
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:40: warning: 'operator NMib::NContainer::TCMap<int, int> *' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:40: warning: 'operator NMib::NContainer::TCMap<int, int> *' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here {{.*}}
	void f_6() { fg_ReadMap(mp_Declared); (void)static_cast<CMap &>(mp_Declared).f_FindEqual(1); } // C [5.4.9]
};
