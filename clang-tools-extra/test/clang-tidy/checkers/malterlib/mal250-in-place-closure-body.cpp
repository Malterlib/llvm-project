// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibRunsGivenFunctionInPlace: a local closure that is in place (kept in a local that is only called, or given by name to
// a parameter that runs it in place) is part of the function's body. Every use of the captured callable in its body (by
// reference, by copy, by init capture, through a reference bound to it, in a nested closure that is in place) is judged
// exactly as the same use written in the function's body: called, given to a parameter declared so: clean; kept, moved
// out, copied into something that leaves, thrown, new'ed, stored: reported. W: reported, C: clean.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using NMib::fg_Move;
struct CRun { int operator () (int) const; };
template <typename F> int fg_Gives(DMibRunsGivenFunctionInPlace F &&_f) { return 0 * static_cast<int>(sizeof(_f)); }
template <typename F> int fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return 0 * static_cast<int>(sizeof(_f)); }
template <typename F> int fg_Other(F &&_f);
template <typename F> F &fg_SlotOf();
int fg_CalledByCopy(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { (void)_f(1); (void)fg_InPlace(_f); }; // C: the copy is only called, or given to a parameter declared so
	l();
	return 0;
}
int fg_CalledByName(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [&] { (void)_f(1); };
	return fg_Gives(l); // C: a local closure given by name to a parameter that runs it in place, its body only calls
}
int fg_ThrownCopy(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { throw CRun{_f}; }; // W: a copy of the callable is thrown
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'fg_ThrownCopy' is declared to call the callable it is given only before it returns ({{.*}}
	l();
	return 0;
}
int fg_ThrownName(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { throw _f; }; // W: the callable is thrown
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'fg_ThrownName' is declared to call the callable it is given only before it returns ({{.*}}
	l();
	return 0;
}
int fg_MovedOut(DMibRunsGivenFunctionInPlace CRun _f)
{
	auto l = [&] { throw fg_Move(_f); }; // W: moved out of the function
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'fg_MovedOut' is declared to call the callable it is given only before it returns (DM{{.*}}
	l();
	return 0;
}
int fg_InitCapture(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [g = _f] { throw CRun{g}; }; // W: an init capture is the callable too
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'fg_InitCapture' is declared to call the callable it is given only before it returns {{.*}}
	l();
	return 0;
}
int fg_InitReference(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [&r = _f] { throw CRun{r}; }; // W: an init capture by reference
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'fg_InitReference' is declared to call the callable it is given only before it return{{.*}}
	l();
	return 0;
}
int fg_Stored(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { fg_SlotOf<CRun>() = _f; }; // W: copied into a slot that outlives the call
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'fg_Stored' is declared to call the callable it is given only before it returns (DMib{{.*}}
	l();
	return 0;
}
int fg_New(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [&] { (void)new CRun(_f); }; // W: new'ed
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'fg_New' is declared to call the callable it is given only before it returns (DMibRun{{.*}}
	l();
	return 0;
}
int fg_GivenOther(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { (void)fg_Other(_f); }; // W: given to a parameter that doesn't run it in place
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'fg_GivenOther' is declared to call the callable it is given only before it returns ({{.*}}
	l();
	return 0;
}
int fg_ThroughReference(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { CRun const &r = _f; throw CRun{r}; }; // W: through a reference bound to it
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'fg_ThroughReference' is declared to call the callable it is given only before it ret{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'fg_ThroughReference' is declared to call the callable it is given only before it ret{{.*}}
	l();
	return 0;
}
int fg_BoundOnly(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { CRun const &r = _f; (void)r; }; // W: a reference bound to it, as in the body
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'fg_BoundOnly' is declared to call the callable it is given only before it returns (D{{.*}}
	l();
	return 0;
}
int fg_Nested(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { auto k = [&] { throw _f; }; k(); }; // W: transitively, a closure in place in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'fg_Nested' is declared to call the callable it is given only before it returns (DMib{{.*}}
	l();
	return 0;
}
int fg_NestedCalls(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { auto k = [&] { (void)_f(1); }; k(); }; // C: the nested closure only calls it
	l();
	return 0;
}
int fg_GivenByNameKeeps(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [_f] { throw _f; }; // W: given by name to a parameter that runs it in place, its body keeps the callable
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'fg_GivenByNameKeeps' is declared to call the callable it is given only before it ret{{.*}}
	return fg_Gives(l);
}
int fg_GivenByNameMovedKeeps(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [&] { (void)new CRun(_f); }; // W: moved to the parameter, the body keeps the callable
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'fg_GivenByNameMovedKeeps' is declared to call the callable it is given only before i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: 'fg_GivenByNameMovedKeeps' is declared to call the callable it is given only before i{{.*}}
	return fg_Gives(fg_Move(l));
}
int fg_BoundStatic(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l = [&_f] { CRun const &r = _f; static CRun const s = CRun{r}; (void)s; }; // W: as in the body
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'fg_BoundStatic' is declared to call the callable it is given only before it returns {{.*}}
	l();
	return 0;
}
