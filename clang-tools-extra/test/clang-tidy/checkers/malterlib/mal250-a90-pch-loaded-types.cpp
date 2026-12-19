// REQUIRES: malterlib-plugin
// RUN: rm -rf %t.dir && mkdir -p %t.dir
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=mal250-a90-pch' -I %S/Inputs -x c++-header %S/Inputs/mal250-a90-pch/types.h -o %t.dir/types.h.pch 2>&1 | count 0
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=mal250-a90-pch' -I %S/Inputs -fsyntax-only -include-pch %t.dir/types.h.pch %s > %t.dir/pch.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=mal250-a90-pch' -I %S/Inputs -fsyntax-only -include mal250-a90-pch/types.h %s > %t.dir/text.txt 2>&1
// RUN: grep -E '(warning|error): ' %t.dir/pch.txt | sed 's|^.*/||' | sort > %t.dir/pch.reports
// RUN: grep -E '(warning|error): ' %t.dir/text.txt | sed 's|^.*/||' | sort > %t.dir/text.reports
// RUN: diff %t.dir/pch.reports %t.dir/text.reports
// RUN: FileCheck --input-file=%t.dir/pch.reports --implicit-check-not=warning: --implicit-check-not=error: %s
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=mal250-a90-pch' -I %S/Inputs -fsyntax-only -DUNNAMED -include-pch %t.dir/types.h.pch %s > %t.dir/unnamed-pch.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=mal250-a90-pch' -I %S/Inputs -fsyntax-only -DUNNAMED -include mal250-a90-pch/types.h %s > %t.dir/unnamed-text.txt 2>&1
// RUN: grep -E '(warning|error): ' %t.dir/unnamed-pch.txt | sed 's|^.*/||' | sort > %t.dir/unnamed-pch.reports
// RUN: grep -E '(warning|error): ' %t.dir/unnamed-text.txt | sed 's|^.*/||' | sort > %t.dir/unnamed-text.reports
// RUN: diff %t.dir/unnamed-pch.reports %t.dir/unnamed-text.reports
// RUN: FileCheck --input-file=%t.dir/unnamed-pch.reports --implicit-check-not=warning: --implicit-check-not=error: %s

// The declarations in a precompiled header (Inputs/mal250-a90-pch/types.h), the code here, the checks run in the
// compile (the plugin, which looks at the unit's own declarations only); the same reports as with the header read as
// text. The derived classes come from the precompiled header as they are first asked: the flag query of the delete
// through the base (every class of the unit derived from the base) and the walk of the unit's definitions before it
// load them, their members and the types those are declared with; the expansion of the related classes walks the
// listed containers' specializations and member functions. No loop of the check runs over an AST container that such
// loading grows (the unit's types, a template's specializations, a declaration context's declarations or lookups, a
// redeclaration chain): each runs over a copy.
// UNNAMED: the unit doesn't name the derived classes: with the precompiled header they are loaded only by the walk of
// the unit's definitions, which runs before the flag sinks are resolved: the delete through the base is reported as
// with the header read as text (both runs pin the same lines).

using namespace NMib::NConcurrency;

namespace NA90
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
#ifndef UNNAMED
		DA90DerivedPointers
#endif
		CBase *mp_pBase = nullptr;

		// W: through the base's virtual destructor: every derived class holds a phase flag.
		void f_Delete() { delete mp_pBase; }
// CHECK-DAG: mal250-a90-pch-loaded-types.cpp:[[@LINE-1]]:21: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here
		// W: an entry removed outside the phase.
		void f_Clear() { mp_Items.f_Clear(); }
// CHECK-DAG: mal250-a90-pch-loaded-types.cpp:[[@LINE-1]]:20: warning:
		// W: through the map's iterator (what a listed container's function gives).
		void f_RemoveFirst() { mp_Items.f_GetIterator().f_Remove(); }
// CHECK-DAG: mal250-a90-pch-loaded-types.cpp:[[@LINE-1]]:26: warning:
		// C: in the phase.
		TCFuture<int> fp_Destroy() override { mp_Items.f_Clear(); co_return 0; }
	};
}
