// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure given (temporary or named) to a parameter of a LOCAL closure's call operator, generic (`auto &&`) or not, is in
// place when that local closure is in place (only called, since its body is a part of the function) and its body only calls
// the parameter, or gives it to a parameter that runs it in place: the body is judged as the function's, so the locals the
// given closure captures aren't kept beyond it. A local closure that keeps its parameter (stores it, makes a coroutine closure
// that captures it: the frame outlives the call) or isn't itself in place keeps what it is given. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CEnc { int f_Color(int) const; };
int fg_Json(int);
void fg_AddRow(int);
inline void *g_pKept;
inline NMib::NFunction::TCFunction<int (int)> g_f;
template <typename tf_FFunction> void fg_RunInPlace(DMibRunsGivenFunctionInPlace tf_FFunction &&_f) { (void)_f(); }
void fg_WaitForCondition(int _Value)
{
	CEnc Enc;
	int Value = _Value;
	auto fWait = [&](auto const &_fCondition) { while (true) { if (_fCondition()) return false; } return true; };
	bool bTimedOut = fWait([&] { return Enc.f_Color(Value) > 0; }); // C: the local closure only calls what it is given
	(void)bTimedOut;
}
void fg_Format(int _Value)
{
	CEnc Enc;
	auto fFormat = [&](auto &&_fFormatID) -> int { return fg_Json(_fFormatID(_Value)); };
	fg_AddRow(fFormat([&](int _V) -> int { return Enc.f_Color(_V); })); // C: a temporary closure to a generic local closure
}
void fg_Named(int _Value)
{
	CEnc Enc;
	auto fCondition = [&] { return Enc.f_Color(_Value) > 0; };
	auto fWait = [&](auto const &_f) { return _f(); };
	(void)fWait(fCondition); // C: named
}
void fg_GivenOn(int _Value)
{
	CEnc Enc;
	auto fWait = [&](auto &&_f) { fg_RunInPlace(_f); };
	fWait([&] { return Enc.f_Color(_Value); }); // C: given on to a parameter that runs it in place
}
void fg_Stored(int _Value)
{
	CEnc Enc;
	auto fKeep = [&](auto &&_f) { g_pKept = &_f; }; // W the closure given is a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where i{{.*}}
	fKeep([&](int _V) { return Enc.f_Color(_V); }); // W: the local closure keeps what it is given
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a p{{.*}}
}
template <typename tf_FFunction> void fg_KeepIt(tf_FFunction &&_f) { g_pKept = &_f; }
void fg_GivenToKeeper(int _Value)
{
	CEnc Enc;
	auto fWait = [&](auto &&_f) { fg_KeepIt(_f); };
	fWait([&] { return Enc.f_Color(_Value); }); // W: given on to a parameter that doesn't run it in place
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a p{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:9: warning: '_Value' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
void fg_LocalClosureLeaves(int _Value)
{
	CEnc Enc;
	auto fWait = [&](auto const &_f) { return _f(); };
	g_f = [&](int) { return fWait([&] { return Enc.f_Color(_Value); }); }; // W: the local closure is used from one that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a p{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:9: warning: '_Value' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:9: warning: 'fWait' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
}

// A parameter of a declared function-object type (`TCFunction<...> const &`, not `auto &&`) that the local closure only tests
// (`if (_fUpdate)`) and calls: the closure converted to it is in place too. Kept in a variable, it leaves.
using FUpdate = NMib::NFunction::TCFunction<void (int)>;
int fg_FunctionObjectParameter(int _Value)
{
	int Result = 0;
	auto fUpdate = [&](FUpdate const &_fUpdate) -> int { if (_fUpdate) _fUpdate(_Value); return Result; };
	int Earlier = _Value + 1;
	return fUpdate([&](int _V) { Result = _V + Earlier; }); // C: only tested and called
}
inline FUpdate g_fUpdate;
int fg_FunctionObjectKept(int _Value)
{
	int Result = 0;
	auto fUpdate = [&](FUpdate const &_fUpdate) -> int { if (_fUpdate) g_fUpdate = _fUpdate; return Result; };
	int Earlier = _Value + 1;
	return fUpdate([&](int _V) { Result = _V + Earlier; }); // W: the local closure keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'Earlier' ends with its scope, but a view of it (its address, a reference to it or to{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: 'Result' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
