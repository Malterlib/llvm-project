// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Fix list 14 item 9, recorded, not fixed: a lambda held in a NAMED local that captures the callable by reference
// and is then called runs it in place, but the verification of DMibRunsGivenFunctionInPlace takes the closure for one
// that can be kept (only a lambda called where it is written is lowered in place): a KNOWN FALSE POSITIVE, pinned
// here so that a change of it is seen.
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"

struct CRun { int operator () (int) const; };

int fg_CalledDirectly(DMibRunsGivenFunctionInPlace CRun const &_f) { return [&] { return _f(1); }(); } // C
int fg_CalledThroughNamed(DMibRunsGivenFunctionInPlace CRun const &_f) // C [oracle batch, item 1: the known false positive is gone, the local closure is in place]
{
	auto Call = [&] { return _f(1); };
	return Call();
}
