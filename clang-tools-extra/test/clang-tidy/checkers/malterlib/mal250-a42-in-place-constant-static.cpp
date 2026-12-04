// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-coroutine-lambda-call.Engine: new}}" -- -I %S/Inputs

// DMibRunsGivenFunctionInPlace verified by the new engine in the constant initializer of a static (the named kind "a
// constant-initialized static: its initializer never runs"): when the static's value is a number, an enumerator, a bool
// or null, nothing written in its initializer runs, also a lambda held in a local there that captures (it can be made
// only there). A static whose initializer runs, and one whose value could hold a closure, are judged as code that runs.
// `// W` reported, `// C` clean.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CRun { int operator () () const { return 0; } };
int fg_NotConstant();
enum class EOnce { e0 };

int fg_Static(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	static int Once = [&] {
		auto l2 = [&] { CRun l = CRun{_f}; (void)l; }; // C
		l2();
		return 0;
	}();
	(void)Once;
	return 0;
}

int fg_StaticNested(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	static bool Once = [&] {
		auto l2 = [&] {
			auto l3 = [_f] { CRun l = CRun{_f}; (void)l; }; // C
			l3();
		};
		l2();
		return true;
	}();
	(void)Once;
	return 0;
}

int fg_StaticEnum(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	static EOnce const Once[2] = {[&] {
		auto l2 = [&] { CRun l = CRun{_f}; (void)l; }; // C
		l2();
		return EOnce::e0;
	}()};
	(void)Once;
	return 0;
}

int fg_ConstexprLocal(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	constexpr int Once = [&] {
		auto l2 = [&] { CRun l = CRun{_f}; (void)l; }; // C
		l2();
		return 0;
	}();
	return Once;
}

int fg_Plain(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	auto l2 = [&] { CRun l = CRun{_f}; (void)l; }; // W (held in a local; and copied there)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'fg_Plain' is declared to call the callable it is given only before it returns (DMibRunsG{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: 'fg_Plain' is declared to call the callable it is given only before it returns (DMibRunsG{{.*}}
	l2();
	return 0;
}

int fg_StaticRuns(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	static int Once = [&] {
		auto l2 = [&] { CRun l = CRun{_f}; (void)l; }; // W (the initializer runs: it calls what isn't constexpr)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'fg_StaticRuns' is declared to call the callable it is given only before it returns (D{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'fg_StaticRuns' is declared to call the callable it is given only before it returns (D{{.*}}
		l2();
		return fg_NotConstant();
	}();
	(void)Once;
	return 0;
}

struct CHolder { int m_Value; };
int fg_StaticClass(DMibRunsGivenFunctionInPlace CRun const &_f)
{
	static CHolder Once = [&] {
		auto l2 = [&] { CRun l = CRun{_f}; (void)l; }; // W (the value is of a class, which could hold a closure: judged as code that runs)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'fg_StaticClass' is declared to call the callable it is given only before it returns ({{.*}}
		l2();
		return CHolder{0};
	}();
	(void)Once;
	return 0;
}
