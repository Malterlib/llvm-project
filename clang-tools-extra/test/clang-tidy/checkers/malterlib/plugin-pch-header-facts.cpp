// REQUIRES: malterlib-plugin
// RUN: rm -rf %t.dir && mkdir -p %t.dir

// A definition of a precompiled header is checked in the compile that builds it, which its report fails, and in no
// other; what a compile instantiates of the header's templates is checked in that compile.
// RUN: not %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -DWRONG -Werror -x c++-header %S/Inputs/plugin-pch-header-facts.h -o %t.dir/failed.pch 2>&1 | FileCheck --check-prefix=HEADER --implicit-check-not=warning: --implicit-check-not=error: %s
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -DWRONG -x c++-header %S/Inputs/plugin-pch-header-facts.h -o %t.dir/wrong.pch 2>&1 | FileCheck --check-prefix=HEADER --implicit-check-not=warning: --implicit-check-not=error: %s
// HEADER: plugin-pch-header-facts.h:13:{{[0-9]+}}: {{warning|error}}: 'f_Get' is declared to return a part of what it is given
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -DWRONG -DNOTHING -fsyntax-only -include-pch %t.dir/wrong.pch %s 2>&1 | count 0
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -DWRONG -fsyntax-only -include-pch %t.dir/wrong.pch %s 2>&1 | FileCheck --implicit-check-not=warning: --implicit-check-not=error: %s

// The same reports as with the header read as text, but its own.
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -x c++-header %S/Inputs/plugin-pch-header-facts.h -o %t.dir/facts.pch 2>&1 | count 0
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -fsyntax-only -include-pch %t.dir/facts.pch %s 2>&1 | FileCheck --implicit-check-not=warning: --implicit-check-not=error: %s
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -fsyntax-only -include plugin-pch-header-facts.h %s 2>&1 | FileCheck --implicit-check-not=warning: --implicit-check-not=error: %s

// Also with other options than the header was built with, whose rules are then asked of its declarations.
// RUN: cp %S/Inputs/ClangTidyOptions.yaml %t.dir/options.yaml && echo 'KeyTypeAliases: CFactsKey' >> %t.dir/options.yaml
// RUN: %clang -fplugin-arg-malterlib-options-file=%t.dir/options.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -fsyntax-only -include-pch %t.dir/facts.pch %s 2>&1 | FileCheck --implicit-check-not=warning: --implicit-check-not=error: %s

// Nothing walks the whole translation unit, which loads the header.
// RUN: env MALTERLIB_TIDY_COUNT_HEADER_WALKS=1 %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -fsyntax-only -include-pch %t.dir/facts.pch %s 2>&1 | FileCheck --check-prefix=WALKS --implicit-check-not='header walk: {{[^a]}}' %s
// WALKS: warning:

// What the header stores, with what the compile makes, is what a walk of the whole translation unit finds.
// RUN: env MALTERLIB_TIDY_CHECK_HEADER_FACTS=1 %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -x c++-header %S/Inputs/plugin-pch-header-facts.h -o %t.dir/compared.pch 2>&1 | count 0
// RUN: env MALTERLIB_TIDY_CHECK_HEADER_FACTS=1 %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-header-facts -I %S/Inputs -fsyntax-only -include-pch %t.dir/compared.pch %s 2>&1 | FileCheck --check-prefix=FACTS --implicit-check-not=error: %s
// FACTS: header facts: {{[1-9][0-9]*}} definitions, {{[1-9][0-9]*}} of them the compile's, {{[0-9]+}} iterators given, {{[1-9][0-9]*}} derived classes, the same as the walk of the translation unit

#ifndef NOTHING
namespace NHeaderFacts
{
	int *fg_UseTemplate(TCPart<char> &_Part)
	{
		return _Part.f_Get();
	}
	// CHECK-DAG: plugin-pch-header-facts.h:22:{{[0-9]+}}: warning: 'f_Get' is declared to return a part of what it is given

	struct CApp : CPhaseActor
	{
		CBase *mp_pBase = nullptr;
		CPlainBase *mp_pPlain = nullptr;

		// Through the virtual destructor: a class of the header that the unit doesn't name holds a phase flag.
		void f_Delete() { delete mp_pBase; }
		// CHECK-DAG: plugin-pch-header-facts.cpp:[[@LINE-1]]:21: warning: 'm_bDestroyed', the flag of a phase
		void f_DeletePlain() { delete mp_pPlain; }
	};

	int fg_Range(CRanges &_Ranges)
	{
		return *_Ranges.m_Range.begin().m_pValue + *g_fGeneric(&_Ranges.m_Range.m_Value);
	}

	// The compile defines the copy constructor of the header's class.
	CPart fg_Copy(CPart const &_Part)
	{
		return _Part;
	}
}
#endif
