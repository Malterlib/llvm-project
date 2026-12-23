// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// DMibGivenFunctionRunsArgumentInPlace on a callable parameter (p69): the callable given for it runs what IT is given in place.
// Verified at each call: a closure whose parameters are only called, tested or given on in place, a function that declares its own
// parameter DMibRunsGivenFunctionInPlace, a parameter declared the same. In the declaring function a closure given to that
// parameter is in place, and its body is the function's body. (W: reported, C: clean.)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using namespace NMib;
struct CSlots { int f_Next(int _iSlot) const; };
using FInsert = NFunction::TCFunction<void (int _Key, int _Value)>;
inline void *g_pKept;
inline FInsert g_fKept;
template <typename tf_FPopulate>
void fg_BulkLoad(int _Count, DMibRunsGivenFunctionInPlace DMibGivenFunctionRunsArgumentInPlace tf_FPopulate &&_fPopulate)
{
	CSlots Slots;
	int iSlot = 0;
	auto fAdvance = [&] { iSlot = Slots.f_Next(iSlot); };
	auto fPopulateOne = [&](this auto &&_fThis, int _Key, int _Value) -> void // C: with fAdvance, which it calls
		{
			static constexpr bool c_bNoexcept = noexcept(_fPopulate(_fThis));
			if (_Key < _Count && !c_bNoexcept)
				fAdvance();
		}
	;
	_fPopulate(fPopulateOne);
	_fPopulate([&](int _Key, int _Value) { iSlot = Slots.f_Next(_Key + _Value); }); // C: written at the call
	fg_Forward<tf_FPopulate>(_fPopulate)(fPopulateOne); // C: forwarded
}
template <typename tf_FPopulate>
void fg_BulkInsert(DMibRunsGivenFunctionInPlace DMibGivenFunctionRunsArgumentInPlace tf_FPopulate &&_fPopulate)
{
	fg_BulkLoad(10, fg_Forward<tf_FPopulate>(_fPopulate)); // C: declared the same
}
void fg_Erased(DMibRunsGivenFunctionInPlace DMibGivenFunctionRunsArgumentInPlace NFunction::TCFunction<void (FInsert const &)> const &_fPopulate)
{
	CSlots Slots;
	int iSlot = 0;
	_fPopulate([&](int _Key, int _Value) { iSlot = Slots.f_Next(_Key + _Value); }); // C
}
void fg_Pointer(DMibRunsGivenFunctionInPlace DMibGivenFunctionRunsArgumentInPlace void (*_pPopulate)(FInsert const &))
{
	CSlots Slots;
	_pPopulate([&](int _Key, int _Value) { (void)Slots.f_Next(_Key + _Value); }); // C
}

// The callers.
template <typename tf_FInsert> void fg_InsertPairs(DMibRunsGivenFunctionInPlace tf_FInsert &&_fInsert) { _fInsert(1, 2); }
void fg_InsertDeclared(DMibRunsGivenFunctionInPlace FInsert const &_fInsert);
void fg_InsertUndeclared(FInsert const &_fInsert);
struct CInserter { void operator () (DMibRunsGivenFunctionInPlace FInsert const &_fInsert) const; };
struct CInserterUndeclared { void operator () (FInsert const &_fInsert) const; };
void fg_Callers(int _nValues)
{
	fg_BulkLoad(1, [&](auto &&_fInsert) { for (int i = 0; i < _nValues; ++i) _fInsert(i, i); }); // C: only called
	fg_BulkLoad(1, [](auto &&) {}); // C: not used at all
	fg_BulkInsert([&](auto &&_fInsert) { fg_InsertPairs(_fInsert); }); // C: given on in place
	auto fNamed = [&](auto &&_fInsert) { auto fOne = [&] { _fInsert(_nValues, 1); }; fOne(); };
	fg_BulkLoad(1, fNamed); // C: a local closure, that runs it in a closure in place
	fg_Erased([&](FInsert const &_fInsert) { if (_fInsert) _fInsert(_nValues, 1); }); // C: tested and called
	fg_Erased(fg_InsertDeclared); // C: a function that declares its parameter so
	fg_Erased(CInserter()); // C: a call operator that declares it
	fg_Pointer(&fg_InsertDeclared); // C
	fg_Pointer([](FInsert const &_fInsert) { _fInsert(1, 2); }); // C
}
void fg_CallersKeep(int _nValues)
{
	fg_BulkLoad(1, [&](auto &&_fInsert) { g_pKept = (void *)&_fInsert; }); // W: kept
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_fPopulate' of 'fg_BulkLoad' is declared to be a callable that runs what it is given only before it returns ({{.*}}
	fg_Erased([&](FInsert const &_fInsert) { g_fKept = _fInsert; }); // W: copied out
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
	fg_Erased([&](FInsert const &_fInsert) { throw _fInsert; }); // W: thrown
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
	fg_Erased([&](FInsert _fInsert) { g_fKept = fg_Move(_fInsert); }); // W: moved out
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
	fg_Erased([&](FInsert const &_fInsert) { fg_InsertUndeclared(_fInsert); }); // W: given to what isn't declared so
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
	fg_Erased([&](FInsert const &_fInsert) { g_fKept = [&](int _Key, int _Value) { _fInsert(_Key, _Value); }; }); // W: a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_fInsert' is given by reference to const, which callers trust not to be kept beyond the call, but what it des{{.*}}
	fg_Erased([](FInsert const &_fInsert) -> NConcurrency::TCFuture<int> { _fInsert(1, 2); co_return 1; }); // W: a coroutine goes on after it returns
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
	fg_Erased(fg_InsertUndeclared); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
	fg_Erased(CInserterUndeclared()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
	auto fNamed = [&](FInsert const &_fInsert) { g_fKept = _fInsert; };
	fg_Erased(fNamed); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
}
void fg_ParameterUndeclared(NFunction::TCFunction<void (FInsert const &)> const &_fPopulate)
{
	fg_Erased(_fPopulate); // W: the parameter isn't declared to be one
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_fPopulate' of 'fg_Erased' is declared to be a callable that runs what it is given only before it returns (DM{{.*}}
}

// The declaring function's body: what is given is in place only as an argument of that parameter, and its body is judged.
template <typename tf_FPopulate>
void fg_ClosureKeepsLocals(DMibGivenFunctionRunsArgumentInPlace tf_FPopulate &&_fPopulate)
{
	CSlots Slots;
	auto fOne = [&](int _Key, int _Value) { (void)Slots.f_Next(_Key + _Value); }; // W: kept beside, below
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Slots' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
	_fPopulate(fOne);
	g_pKept = (void *)&fOne; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'fOne' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure tha{{.*}}
}
template <typename tf_FPopulate, typename tf_FOther>
void fg_OtherParameter(DMibGivenFunctionRunsArgumentInPlace tf_FPopulate &&_fPopulate, tf_FOther const &_fOther)
{
	CSlots Slots;
	_fOther([&](int _Key, int _Value) { (void)Slots.f_Next(_Key + _Value); }); // W: that parameter isn't declared so
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'Slots' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure th{{.*}}
}
template <typename tf_FPopulate>
void fg_BodyJudged(DMibGivenFunctionRunsArgumentInPlace tf_FPopulate &&_fPopulate, DMibRunsGivenFunctionInPlace FInsert const &_fOnInsert)
{
	_fPopulate([&](int _Key, int _Value) { _fOnInsert(_Key, _Value); }); // C: only called in a closure in place
	_fPopulate([&](int _Key, int _Value) { g_fKept = _fOnInsert; }); // W: kept in the body of a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'fg_BodyJudged' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPl{{.*}}
	_fPopulate([_fOnInsert](int _Key, int _Value) { g_fKept = _fOnInsert; }); // W: a copy of it kept there
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'fg_BodyJudged' is declared to call the callable it is given only before it returns (DMibRunsGivenFunctionInPl{{.*}}
}
void fg_Instantiate()
{
	auto fRun = [](auto &&_fInsert) { _fInsert(1, 2); };
	fg_ClosureKeepsLocals(fRun);
	fg_OtherParameter(fRun, fRun);
	fg_BodyJudged(fRun, FInsert());
}

// Misuses.
struct CLoader { virtual void f_Load(DMibGivenFunctionRunsArgumentInPlace NFunction::TCFunction<void (FInsert const &)> const &_fPopulate); };
struct CLoaderUndeclared : CLoader { void f_Load(NFunction::TCFunction<void (FInsert const &)> const &_fPopulate) override; }; // W: the override
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_fPopulate' of 'f_Load' isn't declared DMibGivenFunctionRunsArgumentInPlace as the same parameter of 'f_Load'{{.*}}
void fg_LaterOnly(NFunction::TCFunction<void (FInsert const &)> const &_fPopulate);
void fg_LaterOnly(DMibGivenFunctionRunsArgumentInPlace NFunction::TCFunction<void (FInsert const &)> const &_fPopulate); // W: a later declaration
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: '_fPopulate' is declared DMibGivenFunctionRunsArgumentInPlace here, but not where 'fg_LaterOnly' is first decl{{.*}}
void fg_OnLambda() { auto fLoad = [](DMibGivenFunctionRunsArgumentInPlace FInsert const &_f) {}; } // W: a lambda's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a parameter of a lambda is declared DMibGivenFunctionRunsArgumentInPlace, which on a lambda is a misuse: it is{{.*}}
using FErased = void (*)(NFunction::TCFunction<void (FInsert const &)> const &);
FErased fg_LostAtConversion() { return &fg_Erased; } // W: a call through the pointer wouldn't verify what is given
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'fg_Erased' is declared DMibRunsGivenFunctionInPlace, which its callers rely on, but it is converted here to w{{.*}}
