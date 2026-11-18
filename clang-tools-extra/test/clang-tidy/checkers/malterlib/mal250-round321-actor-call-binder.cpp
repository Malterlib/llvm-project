// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321, V65: an actor call's arguments go to the parameters of the member function it runs through the one binder, past an explicit object parameter (lines marked // W must warn, // C must stay clean)
#include "malterlib-concurrency.h"
int g_Value;
struct CApp : CActor
{
	// The explicit object parameter takes no argument of the actor call.
	int f_Explicit(this CApp &_This, int *_pAny, DMibStaticStorage int const *_pStatic);
	int f_Implicit(int *_pAny, DMibStaticStorage int const *_pStatic);
};
void fg_Queue(TCActor<CApp> _Actor)
{
	int Local = 0;
	_Actor(&CApp::f_Explicit, &Local, &g_Value); // C
	_Actor(&CApp::f_Explicit, &g_Value, &Local); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_pStatic' is declared to point to what has static storage d{{.*}}
	_Actor(&CApp::f_Implicit, &Local, &g_Value); // C
	_Actor(&CApp::f_Implicit, &g_Value, &Local); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_pStatic' is declared to point to what has static storage d{{.*}}
}
