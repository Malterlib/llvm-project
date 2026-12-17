// REQUIRES: malterlib-plugin
// RUN: rm -rf %t.dir && mkdir -p %t.dir
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=mal250-a90-pch' -I %S/Inputs -x c++-header %S/Inputs/mal250-a90-pch/types.h -o %t.dir/types.h.pch 2>&1 | count 0
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=mal250-a90-pch' -I %S/Inputs -fsyntax-only -include-pch %t.dir/types.h.pch %s > %t.dir/pch.txt 2>&1
// RUN: %clang -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++23 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' '-fplugin-arg-malterlib-header-filter=mal250-a90-pch' -I %S/Inputs -fsyntax-only -include mal250-a90-pch/types.h %s > %t.dir/text.txt 2>&1
// RUN: grep -E '(warning|error): ' %t.dir/pch.txt | sed 's|^.*/||' | sort > %t.dir/pch.reports
// RUN: grep -E '(warning|error): ' %t.dir/text.txt | sed 's|^.*/||' | sort > %t.dir/text.reports
// RUN: diff %t.dir/pch.reports %t.dir/text.reports
// RUN: FileCheck --input-file=%t.dir/pch.reports --implicit-check-not=warning: --implicit-check-not=error: %s

// The declarations in a precompiled header (Inputs/mal250-a90-pch/types.h), the code here, the checks run in the
// compile (the plugin, which looks at the unit's own declarations only); the same reports as with the header read as
// text. The derived classes this unit names come from the precompiled header without their members:
// the flag query of the delete through the base (the unit's end, every class of the unit derived from the base) loads
// them and the types they are declared with while the classes of the unit are visited, and the expansion of the
// related classes loads what the listed containers' member functions give while it visits their specializations. No
// loop of the check may run over an AST container that such loading grows (the unit's types, a template's
// specializations, a declaration context's declarations or lookups, a redeclaration chain): each runs over a copy.

using namespace NMib::NConcurrency;

#ifndef PART
namespace NA90
{
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
		DA90DerivedPointers
		CBase *mp_pBase = nullptr;

		// W: through the base's virtual destructor: every derived class holds a phase flag.
		void f_Delete() { delete mp_pBase; }
// CHECK-DAG: mal250-a90-pch-loaded-types.cpp:[[@LINE-1]]:21: warning: assigning the object overwrites 'm_bDestroyed', the flag of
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
#else
namespace NA90
{
	struct CPlain
	{
		int m_Value = 0;
	};
	void fg_Other();
	// W: a part kept by a closure called after another call (DMibReturnsPart, a rule judged in the bodies alone).
	int *fP_Part(DMibReturnsPart() CPlain *_p) { int *p = &_p->m_Value; auto fL = [&] { (void)p; }; fg_Other(); fL(); return p; }
}
#endif
