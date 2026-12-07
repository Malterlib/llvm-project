// A function given the object of the actor its caller runs on at each call
// uses it as its own actor's (StorageModel's call index): with a precompiled
// header, the calls the header holds count too, as without it. The index
// walks the whole translation unit when the traversal scope is limited (the
// plugin's), not the scope alone, which leaves out what the header holds. What
// the header's compile and this one report together is what this compile
// reports without the header.
// REQUIRES: malterlib-plugin
// RUN: rm -rf %t.dir && mkdir -p %t.dir
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-coroutine-reference-capture,malterlib-actor-dispatch-this' '-fplugin-arg-malterlib-header-filter=plugin-pch-own-actor-calls' -I %S/Inputs -x c++-header %S/Inputs/plugin-pch-own-actor-calls.h -o %t.dir/header.pch > %t.dir/header.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-coroutine-reference-capture,malterlib-actor-dispatch-this' '-fplugin-arg-malterlib-header-filter=plugin-pch-own-actor-calls' -I %S/Inputs -fsyntax-only -include-pch %t.dir/header.pch %s > %t.dir/pch.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fpch-instantiate-templates -fplugin-arg-malterlib-checks='-*,malterlib-coroutine-reference-capture,malterlib-actor-dispatch-this' '-fplugin-arg-malterlib-header-filter=plugin-pch-own-actor-calls' -I %S/Inputs -fsyntax-only %s > %t.dir/nopch.txt 2>&1
// RUN: cat %t.dir/header.txt %t.dir/pch.txt | grep -E '(warning|error): ' | sed 's|^.*/||' | sort > %t.dir/pch.reports
// RUN: grep -E '(warning|error): ' %t.dir/nopch.txt | sed 's|^.*/||' | sort > %t.dir/nopch.reports
// RUN: diff %t.dir/pch.reports %t.dir/nopch.reports
// RUN: FileCheck --input-file=%t.dir/nopch.reports --implicit-check-not=warning: --implicit-check-not=error: %s

// The reports, sorted:
// CHECK: plugin-pch-own-actor-calls.cpp:30:24: warning: a TCFuture coroutine lambda uses 'Value', which it captures by reference, after a suspension{{.*}}[malterlib-coroutine-reference-capture]
// CHECK-NEXT: plugin-pch-own-actor-calls.h:18:69: warning: 'fg_ReadApp' is given the object of an actor, which it uses like 'this'{{.*}}[malterlib-actor-dispatch-this]

#include "plugin-pch-own-actor-calls.h"

namespace NOwnCalls
{
	// W: given another actor in the header (without the header's calls, the
	// index took every call to give the actor it runs on).
	TCFuture<int> fg_ReadApp(CApp *_pThis)
	{
		return fg_CallSafe([&Value = _pThis->m_Value]() -> TCFuture<int> { co_await fg_Work(); co_return Value; });
	}
	TCFuture<int> CApp::f_Read() { return fg_ReadApp(this); }
	// C: its only call, in the header, gives the actor it runs on (without the
	// header's calls, the index saw none and credited nothing).
	TCFuture<int> fg_ReadOnlyHeaderCall(CApp *_pThis)
	{
		return fg_CallSafe([&Value = _pThis->m_Value]() -> TCFuture<int> { co_await fg_Work(); co_return Value; });
	}
}
