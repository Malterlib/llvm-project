// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CVec'}}" -- -I %S/Inputs
// CVec is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Round 320 review finding R320-12: constructor writes after it started a coroutine of the object. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Connect();
struct CVec { int &operator [] (int); int const &operator [] (int) const; void f_Insert(int); void f_Clear(); };
struct CApp : CActor
{
	CApp()
	{
		mp_V.f_Insert(1); // C
		f_Read();
		mp_V.f_Clear(); // C (round 321 rewrite: limits: what a constructor starts is not followed)
		mp_V.f_Insert(2); // C (round 321 rewrite: limits: what a constructor starts is not followed)
	}
	TCFuture<int> f_Read()
	{
		int const *p = &mp_V[0];
		co_await fg_Connect();
		co_return *p;
	}
	DMibSetInConstructor CVec mp_V;
};
