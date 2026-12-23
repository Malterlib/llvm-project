// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// DMibRunsGivenFunctionInPlace on a parameter that is a POINTER to a function object (p89): what it points to is the callable.
// Testing the pointer, testing or calling what it points to (`(*_p)()`, `_p->operator () ()`), giving the pointer or the object on
// to a parameter declared so, and giving the ADDRESS of a callable declared so (or of a local closure) to one are in place. The
// pointer kept, the object copied out, and either given to anything else are reported. (W: reported, C: clean.)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using FGet = NMib::NFunction::TCFunction<int ()>;
inline FGet const *g_pKept;
inline FGet g_Kept;
void fg_Unknown(FGet const *_pGet);
void fg_UnknownReference(FGet const &_fGet);
int fg_Context(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	if (_pGet && *_pGet) // C: the pointer and the object tested
		return (*_pGet)(); // C
	if (_pGet != nullptr && !_pGet->f_IsEmpty()) // C
		return _pGet->operator () (); // C
	return 0;
}
int fg_ContextReference(DMibRunsGivenFunctionInPlace FGet const &_fGet)
{
	if (_fGet)
		return _fGet();
	return fg_Context(&_fGet); // C: the address of a callable in place
}
int fg_GivenOn(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	if (!_pGet)
		return fg_Context(nullptr);
	return fg_Context(_pGet) + fg_ContextReference(*_pGet); // C: the pointer, and what it points to
}
int fg_InClosure(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	auto fGet = [&] { return (*_pGet)(); };
	auto fCopied = [_pGet] { return _pGet ? (*_pGet)() : 0; };
	return fGet() + fCopied(); // C: called in closures in place
}
int fg_Local(int _Value)
{
	int Local = _Value;
	FGet fGet = [&] { return Local; };
	return fg_Context(&fGet); // C: the address of a local closure
}

// (The controls.)
void fg_KeepsPointer(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	g_pKept = _pGet; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_pGet' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designat{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:12: warning: 'fg_KeepsPointer' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionIn{{.*}}
}
void fg_CopiesObject(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	g_Kept = *_pGet; // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'fg_CopiesObject' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionIn{{.*}}
}
FGet fg_ReturnsCopy(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	return *_pGet; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_ReturnsCopy' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInP{{.*}}
}
void fg_GivesPointer(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	fg_Unknown(_pGet); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'fg_GivesPointer' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionIn{{.*}}
	fg_UnknownReference(*_pGet); // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'fg_GivesPointer' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionIn{{.*}}
}
void fg_GivesAddress(DMibRunsGivenFunctionInPlace FGet const &_fGet)
{
	fg_Unknown(&_fGet); // W: not declared to run it in place
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'fg_GivesAddress' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionIn{{.*}}
}
void fg_KeepsAddress(DMibRunsGivenFunctionInPlace FGet const &_fGet)
{
	g_pKept = &_fGet; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fGet' is given by reference to const, which callers trust not to be kept beyond the call, but what it design{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:12: warning: 'fg_KeepsAddress' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionIn{{.*}}
}
void fg_Throws(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	throw *_pGet; // W
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'fg_Throws' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPlace){{.*}}
}
void fg_ClosureLeaves(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	g_Kept = [_pGet] { return (*_pGet)(); }; // W: a closure that leaves holds the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_pGet' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designat{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:12: warning: 'fg_ClosureLeaves' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionI{{.*}}
}
void fg_ClosureInPlaceKeeps(DMibRunsGivenFunctionInPlace FGet const *_pGet)
{
	auto fKeep = [_pGet] { g_pKept = _pGet; }; // W: kept in the body of a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_pGet' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designat{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'fg_ClosureInPlaceKeeps' is declared to call the callable it is given only before it returns (DMibRunsGivenFun{{.*}}
	fKeep();
}
