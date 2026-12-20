// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A call through a function pointer reads the parameters its declaration writes (D28: a pointer's own declarator carries the
// parameter annotations). A function type that was REBUILT (a closure written in a statement expression) is written with no
// parameter declarations: nothing of it is declared, and the call is judged as any call through a pointer with none.
// W: reported, as any call through a pointer whose result isn't declared; the check runs on it (no crash).
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using TV = int *;
void fg_Need(DMibStaticStorage TV _p);
TV fg_IdF(TV _p);
struct S
{
	DMibStaticStorage TV m_p = nullptr;
	DMibStaticStorage TV f_SGet() const { return m_p; }
	int m_i;
	S() : m_i(({
		TV (*pft0)(TV) = fg_IdF;
		fg_Need([=] { return pft0(f_SGet()); }()); // W: what a pointer gives isn't declared static
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
		0; }))
	{
	}
};
void fg_Call(TV (*_pf)(TV), TV _p)
{
	fg_Need(_pf(_p)); // W: a pointer written with its parameters, its result isn't declared static
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
	fg_Need([=] { return _pf(_p); }()); // W: in a closure called where it is made
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
}
