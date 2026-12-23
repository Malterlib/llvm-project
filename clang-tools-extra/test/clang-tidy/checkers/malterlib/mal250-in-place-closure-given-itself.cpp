// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A local closure given ITSELF as an argument (the recursive generic lambda, `fLayout(fLayout, ...)`, p88) is in place when it is
// otherwise: what its body does with the parameter decides, in one fixpoint with the closures of the function. What it is given
// is in place as well when a closure written in its body that is in place calls or captures it, or when it is given on to another
// local closure that runs it in place. A body that keeps, moves out, throws or stores the parameter, a closure in it that leaves
// with it, and a cycle with one closure that keeps, are reported as before. (W: reported, C: clean.)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CEnc { int f_Color(int) const; };
inline void *g_pKept;
inline NMib::NFunction::TCFunction<void ()> g_fKept;
void fg_Take(NMib::NFunction::TCFunction<void ()> &&_f);
template <typename tf_FFunction> void fg_RunInPlace(DMibRunsGivenFunctionInPlace tf_FFunction &&_f) { _f(); }
int fg_Layout(int _nValues)
{
	CEnc Enc;
	int Sum = 0;
	auto fAt = [&](int _i) -> int { return Enc.f_Color(_i); };
	auto fLayout = [&](auto &&_fLayout, int _iFirst, int _iLast) -> void // C: with itself, and with fAt, which it calls
		{
			if (_iFirst >= _iLast)
				return;
			Sum += fAt(_iFirst);
			_fLayout(_fLayout, _iFirst + 1, _iLast);
		}
	;
	fLayout(fLayout, 0, _nValues);
	return Sum;
}
int fg_ByValue(int _nValues)
{
	CEnc Enc;
	auto fCount = [&](auto _fCount, int _i) -> int { return _i ? _fCount(_fCount, _i - 1) + Enc.f_Color(_i) : 0; }; // C: a copy of itself
	return fCount(fCount, _nValues);
}
int fg_Nested(int _nValues)
{
	CEnc Enc;
	int Sum = 0;
	auto fWalk = [&](auto const &_fWalk, int _i) -> void // C: a closure in place in the body calls it, another captures it
		{
			auto fNext = [&] { if (_i) _fWalk(_fWalk, _i - 1); };
			fNext();
			fg_RunInPlace([&] { Sum += Enc.f_Color(_i); });
			fg_RunInPlace([&] { if (_i > 100) _fWalk(_fWalk, 0); });
		}
	;
	fWalk(fWalk, _nValues);
	return Sum;
}
int fg_TwoClosures(int _nValues)
{
	CEnc Enc;
	auto fEven = [&](auto &&_fEven, auto &&_fOdd, int _i) -> int { return _i ? _fOdd(_fEven, _fOdd, _i - 1) : Enc.f_Color(0); };
	auto fOdd = [&](auto &&_fEven, auto &&_fOdd, int _i) -> int { return _i ? _fEven(_fEven, _fOdd, _i - 1) : Enc.f_Color(1); };
	return fEven(fEven, fOdd, _nValues); // C: a cycle of two, each given both
}
int fg_GivenOn(int _nValues)
{
	CEnc Enc;
	auto fRun = [&](auto &&_f) { return _f(_nValues); };
	auto fOuter = [&](auto &&_f) { return fRun(_f); };
	return fOuter([&](int _i) { return Enc.f_Color(_i); }); // C: given on to another local closure that only calls it
}
int fg_ExplicitObject(int _nValues)
{
	CEnc Enc;
	auto fSelf = [&](this auto &&_fSelf, auto &&_fOther, int _i) -> int { return _i ? _fSelf(_fOther, _i - 1) : _fOther(_i); };
	return fSelf([&](int _i) { return Enc.f_Color(_i); }, _nValues); // C: the parameter after the object, only called
}

// (The controls: the body does something else with what it is given.)
void fg_Kept(int _nValues)
{
	CEnc Enc;
	auto fKeep = [&](auto &&_fKeep, int _i) -> void // W: its address is kept
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
		{
			g_pKept = (void *)&_fKeep;
			if (_i)
				_fKeep(_fKeep, Enc.f_Color(_i));
		}
	;
	fKeep(fKeep, _nValues);
}
void fg_Stored(int _nValues)
{
	CEnc Enc;
	auto fStore = [&](auto &&_fStore, int _i) -> void // W: a closure that leaves captures it
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
		{
			g_fKept = [&_fStore] { _fStore(_fStore, 0); };
			if (_i)
				_fStore(_fStore, Enc.f_Color(_i));
		}
	;
	fStore(fStore, _nValues);
}
void fg_MovedOut(int _nValues)
{
	CEnc Enc;
	auto fMove = [&](auto &&_fMove, int _i) -> void // W: moved into what isn't declared to run it in place
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
		{
			if (_i)
				fg_Take([fHeld = NMib::fg_Move(_fMove)] { fHeld(fHeld, 0); });
			(void)Enc.f_Color(_i);
		}
	;
	fMove(fMove, _nValues);
}
void fg_Thrown(int _nValues)
{
	CEnc Enc;
	auto fThrow = [&](auto _fThrow, int _i) -> void // W: thrown
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
		{
			if (Enc.f_Color(_i))
				throw _fThrow;
		}
	;
	fThrow(fThrow, _nValues);
}
void fg_CycleKeeps(int _nValues)
{
	CEnc Enc;
	auto fFirst = [&](auto &&_fFirst, auto &&_fSecond, int _i) -> void { if (_i) _fSecond(_fFirst, _fSecond, Enc.f_Color(_i)); }; // W: the other one of the cycle keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
	auto fSecond = [&](auto &&_fFirst, auto &&_fSecond, int _i) -> void
		{
			g_pKept = (void *)&_fFirst;
			if (_i)
				_fFirst(_fFirst, _fSecond, _i - 1);
		}
	;
	fFirst(fFirst, fSecond, _nValues);
}
void fg_ExplicitObjectKeeps(int _nValues)
{
	CEnc Enc;
	auto fSelf = [&](this auto &&_fSelf, auto &&_fOther) -> void { g_pKept = (void *)&_fOther; }; // W the closure given is a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where i{{.*}}
	fSelf([&](int _i) { return Enc.f_Color(_i + _nValues); }); // W: the parameter after the object is kept
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'Enc' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:9: warning: '_nValues' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure{{.*}}
}
