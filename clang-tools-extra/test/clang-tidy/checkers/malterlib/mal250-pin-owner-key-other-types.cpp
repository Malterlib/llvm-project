// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Owner: between the addition and the removal, a store through a pointer changes only a variable of a compatible type, and a
// call only what its arguments reach by their declared types: an int reaches no pointer to the state (N8).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<NMib::NStr::CStr, int>;
struct CState { DMibActorEntries(Destroy, Owner) CMap m_Owned; };
struct CReach { CState **m_ppState = nullptr; void f_Change(); void f_Look() const; };
void fg_Int(int *_pValue);
void fg_Double(double &_Value);
void fg_Reaches(CReach &_Reach);
void fg_Void(void *_p);
struct CApp : CPhaseActor
{
	CState *mp_pCur = nullptr;
	CState *mp_pOther = nullptr;
	CState **mp_ppCur = &mp_pCur;
	int *mp_pInt = nullptr;
	double mp_Double = 0;
	CReach mp_Reach;
	void f_1() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; *mp_pInt = 1; mp_pCur->m_Owned.f_Remove(K); } // C [5.7.4] a store of an int
	void f_4() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; fg_Double(mp_Double); mp_pCur->m_Owned.f_Remove(K); } // C [5.7.4]
	void f_11() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; *mp_ppCur = mp_pOther; mp_pCur->m_Owned.f_Remove(K); } // W [5.7.4] a store of that type
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:100: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:100: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by {{.*}}
	void f_15() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_Reach.f_Look(); mp_pCur->m_Owned.f_Remove(K); } // C [5.7.4] a const one
	void f_13() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; fg_Void(mp_pInt); mp_pCur->m_Owned.f_Remove(K); } // W [5.7.4] a pointer to void reaches everything
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:95: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:95: warning: 'm_Owned' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by {{.*}}
};
