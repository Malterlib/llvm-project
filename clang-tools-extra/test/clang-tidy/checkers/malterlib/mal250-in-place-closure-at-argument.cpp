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
struct CFunction
{
	template <typename tf_FFunction>
	CFunction(DMibKeepsArgument tf_FFunction &&_fFunction) : mp_pFunction((void *)&_fFunction) {}
	void operator () () const;
	void *mp_pFunction;
};
void fg_ProcessConst(DMibRunsGivenFunctionInPlace CFunction const &_fFunction);
template <typename F> int fg_InPlaceByValue(DMibRunsGivenFunctionInPlace F _f) { return 0; }
int fg_AtArgumentCopy(DMibRunsGivenFunctionInPlace CRun const &_f) { return fg_InPlace([_f](int i) { return _f(i); }); } // C: only calls the copy
int fg_AtArgumentCopyByValue(DMibRunsGivenFunctionInPlace CRun _f) { return fg_InPlace([_f](int i) { return _f(i); }); } // C
int fg_AtArgumentByValue(DMibRunsGivenFunctionInPlace CRun _f) { return fg_InPlaceByValue([_f](int i) { return _f(i); }); } // C: a closure taken by value, run in place
int fg_AtArgumentInit(DMibRunsGivenFunctionInPlace CRun _f) { return fg_InPlace([g = _f](int i) { return g(i); }); } // C: an init capture
int fg_AtArgumentNested(DMibRunsGivenFunctionInPlace CRun _f) { return fg_InPlace([_f](int i) { return fg_InPlace([_f](int j) { return _f(j); }); }); } // C: transitively
int fg_AtArgumentThrown(DMibRunsGivenFunctionInPlace CRun _f) { return fg_InPlace([_f](int i) { throw _f; return 0; }); } // W: the copy is thrown
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'fg_AtArgumentThrown' is declared to call the callable it is given only before it ret{{.*}}
int fg_AtArgumentInitThrown(DMibRunsGivenFunctionInPlace CRun _f) { return fg_InPlace([g = _f](int i) { throw g; return 0; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'fg_AtArgumentInitThrown' is declared to call the callable it is given only before it{{.*}}
int fg_AtArgumentNestedThrown(DMibRunsGivenFunctionInPlace CRun _f) { return fg_InPlace([_f](int i) { return fg_InPlace([_f](int j) { throw _f; return 0; }); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: 'fg_AtArgumentNestedThrown' is declared to call the callable it is given only before {{.*}}
void fg_HolderCalls(DMibRunsGivenFunctionInPlace CRun const &_f) { auto l = [_f] { _f(1); }; fg_ProcessConst(l); } // C: a local closure by name to a temporary holder bound to an in-place parameter
void fg_HolderCallsByReference(DMibRunsGivenFunctionInPlace CRun const &_f) { auto l = [&] { _f(1); }; fg_ProcessConst(l); } // C
void fg_HolderThrows(DMibRunsGivenFunctionInPlace CRun const &_f) { auto l = [_f] { throw _f; }; fg_ProcessConst(l); } // W: its body keeps the callable
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'fg_HolderThrows' is declared to call the callable it is given only before it returns{{.*}}
void fg_HolderThrowsByReference(DMibRunsGivenFunctionInPlace CRun const &_f) { auto l = [&] { throw _f; }; fg_ProcessConst(l); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'fg_HolderThrowsByReference' is declared to call the callable it is given only before{{.*}}
