// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What is given to a DMibOwnActor parameter is verified at each call, which a call through a pointer can't be: a pointer to a
// function with such a parameter is reported where it is formed.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CApp;
void fg_Work(DMibOwnActor CApp *_pThis);
void fg_WorkReference(DMibOwnActor CApp &_This);
void fg_Plain(CApp *_pApp);
void fg_Run(void (*_f)(CApp *), CApp *_pApp);
struct CHelper { void f_Work(DMibOwnActor CApp *_pThis); static void fs_Work(DMibOwnActor CApp *_pThis); };
inline void (*g_f)(CApp *) = nullptr;
struct CApp : CPhaseActor
{
	CHelper mp_Helper;
	void f_1() { void (*f)(CApp *) = &fg_Work; f(this); } // W [8.4.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:36: warning: a pointer to 'fg_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:36: warning: a pointer to 'fg_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
	void f_2() { g_f = fg_Work; } // W [8.4.3] without the &
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:21: warning: a pointer to 'fg_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:21: warning: a pointer to 'fg_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
	void f_3() { auto &f = fg_WorkReference; f(*this); } // W [8.4.3] a reference to the function
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:25: warning: a pointer to 'fg_WorkReference' is formed, whose parameter '_This' is declared to be the actor its function works for (DMibOwnActor): a call{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:25: warning: a pointer to 'fg_WorkReference' is formed, whose parameter '_This' is declared to be the actor its function works for (DMibOwnActor): a call{{.*}}
	void f_4() { fg_Run(&fg_Work, this); } // W [8.4.3] as an argument
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:23: warning: a pointer to 'fg_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:23: warning: a pointer to 'fg_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
	void f_5() { auto pm = &CHelper::f_Work; (mp_Helper.*pm)(this); } // W [8.4.3] a pointer to member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:26: warning: a pointer to 'f_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:26: warning: a pointer to 'f_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through {{.*}}
	void f_6() { auto f = &CHelper::fs_Work; f(this); } // W [8.4.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:25: warning: a pointer to 'fs_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:25: warning: a pointer to 'fs_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
	void f_7() { TCFunction<void (CApp *)> f = &fg_Work; f(this); } // W [8.4.3]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:46: warning: a pointer to 'fg_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:46: warning: a pointer to 'fg_Work' is formed, whose parameter '_pThis' is declared to be the actor its function works for (DMibOwnActor): a call through{{.*}}
	void f_11() { fg_Work(this); fg_WorkReference(*this); mp_Helper.f_Work(this); CHelper::fs_Work(this); } // C [8.4.1] called directly
	void f_12() { fg_Run(&fg_Plain, this); } // C [8.4.3] no such parameter
	void f_13() { (fg_Work)(this); } // C [8.4.3] the callee of a call
};
