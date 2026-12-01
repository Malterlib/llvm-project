// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// N2: a view carried in a struct given to a function in another translation
// unit that writes through it; returned; given to a constructor; captured.
#include "malterlib-actor-phase.h"
// Mechanism 2, part c: the struct-carried view of an annotated slot that leaves by a trivial copy; a whole execution.
struct CView { int const **m_pp; };
void fg_Need(DMibStaticStorage int const *_p);
// In another translation unit: void fg_Corrupt(CView _v) { thread_local int t_X; *_v.m_pp = &t_X; }
void fg_Corrupt(CView _v);
void fg_Param(DMibStaticStorage int const *_pA)
{
	CView v{&_pA};
	fg_Corrupt(v); // B: _pA now points to a thread_local
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_pA' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
	fg_Need(_pA); // and is passed on as static
}
DMibStaticStorage int const *g_pGlobal = nullptr;
void fg_Global()
{
	CView v{&g_pGlobal};
	fg_Corrupt(v); // B: g_pGlobal now points to a thread_local
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'g_pGlobal' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
}
CView fg_Give()
{
	CView v{&g_pGlobal};
	return v; // B: the caller can write anything into g_pGlobal
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'g_pGlobal' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
}
void fg_Caller()
{
	int Local = 0;
	*fg_Give().m_pp = &Local; // the write: not an annotated declaration
}
struct CHolder { CHolder(CView _v); };
void fg_Ctor()
{
	CView v{&g_pGlobal};
	CHolder h(v); // B
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'g_pGlobal' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
	(void)h;
}
void fg_Lambda()
{
	CView v{&g_pGlobal};
	auto l = [v] { int Local = 0; *v.m_pp = &Local; }; // B: written through the copy in the closure
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'g_pGlobal' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:12: warning: 'g_pGlobal' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
	l(); // known duplicate (17e): the view captured by copy is reported at the capture, and again here
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'g_pGlobal' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
}
void fg_LambdaInPlace()
{
	CView v{&g_pGlobal};
	[v] { int Local = 0; *v.m_pp = &Local; }(); // B
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_pGlobal' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it h{{.*}}
}
