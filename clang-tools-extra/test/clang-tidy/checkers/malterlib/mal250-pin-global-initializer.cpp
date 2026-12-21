// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The initializer of a global or static member is code of no phase and no object: a removal, a holder replaced and a lost
// annotation in it are reported.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CApp : CPhaseActor { DMibActorEntries(Destroy) CMap mp_M; CState mp_State; static int ms_Cleared; static int ms_Read; };
CApp &fg_App();
int fg_Count(CMap &_Map);
int g_Removed = (fg_App().mp_M.f_Clear(), 1); // W [5.1.10]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:18: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:18: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
int CApp::ms_Cleared = (fg_App().mp_M.f_Clear(), 1); // W [5.1.10] of a static member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:25: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:25: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
int g_InClosure = [] { fg_App().mp_M.f_Clear(); return 1; }(); // W [5.1.10]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:24: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:24: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
int g_Replaced = (fg_App().mp_State = CState(), 1); // W [5.1.10]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:19: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:19: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own o{{.*}}
int g_Given = fg_Count(fg_App().mp_M); // W [5.1.10] a lost annotation
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:24: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Count', whose parameter '_{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:24: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Count', whose parameter '_{{.*}}
CMap *g_pMap = &fg_App().mp_M; // W [5.1.10]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it is bound here to 'g_pMap', which doesn't declare it DMibActorEntries; declare it,{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it is bound here to 'g_pMap', which doesn't declare it DMibActorEntries; declare it,{{.*}}
DMibActorEntries(Destroy) CMap *g_pDeclared = &fg_App().mp_M; // C [5.1.10] the global declares it
template <typename t_CType> int g_Generic = (fg_App().mp_M.f_Clear(), sizeof(t_CType)); // W [5.1.10]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:46: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on{{.*}}
int g_Instantiated = g_Generic<int>; // C [5.1.10]
int g_Read = fg_App().mp_M.f_FindEqual(1) != nullptr; // C [5.1.10]
int CApp::ms_Read = fg_App().mp_M.f_FindEqual(1) != nullptr; // C [5.1.10]
int g_Own = [] { CMap Local; Local.f_Clear(); return 1; }(); // C [5.3.9] its own storage
