// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	void f_2() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; fg_Int(mp_pInt); mp_pCur->m_Owned.f_Remove(K); } // C [5.7.4] a call that reaches an int
	void f_3() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; *mp_pInt = 1; fg_Int(mp_pInt); mp_pCur->m_Owned.f_Remove(K); } // C [5.7.4] both
	void f_12() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; fg_Reaches(mp_Reach); mp_pCur->m_Owned.f_Remove(K); } // W [5.7.4] reached through a member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Owned{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Owned{{.*}}
	void f_14() { auto K = fg_RandomID(mp_pCur->m_Owned); mp_pCur->m_Owned[K]; mp_Reach.f_Change(); mp_pCur->m_Owned.f_Remove(K); } // W [5.7.4] a non-const member function on it
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_Owned{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_Owned{{.*}}
};
