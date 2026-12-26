// REQUIRES: malterlib-plugin
// RUN: rm -rf %t.dir && mkdir -p %t.dir

// Wherever a wrong body is written, the compile of the precompiled header or that of the unit reports it: together what one compile reports that
// reads the header as text. (Objective-C++, for its blocks and methods.)
// DEFINE: %{flags} = -fplugin-arg-malterlib-options-file=%S/Inputs/ClangTidyOptions.yaml -std=c++2c -fblocks -fpch-instantiate-templates -Wno-everything -ferror-limit=0 -fplugin-arg-malterlib-checks='-*,malterlib-actor-phase' -fplugin-arg-malterlib-header-filter=plugin-pch-places -I %S/Inputs
// RUN: %clang %{flags} -x objective-c++ -fsyntax-only -include plugin-pch-places.h %s 2>&1 | grep 'warning: ' | sort -u > %t.dir/text.txt
// RUN: %clang %{flags} -x objective-c++-header %S/Inputs/plugin-pch-places.h -o %t.dir/places.pch > %t.dir/header.txt 2>&1
// RUN: %clang %{flags} -x objective-c++ -fsyntax-only -include-pch %t.dir/places.pch %s > %t.dir/unit.txt 2>&1
// RUN: cat %t.dir/header.txt %t.dir/unit.txt | grep 'warning: ' | sort -u > %t.dir/build.txt
// RUN: diff %t.dir/text.txt %t.dir/build.txt
// RUN: FileCheck --input-file=%t.dir/unit.txt %s
// RUN: grep -c 'what has static storage duration' %t.dir/build.txt | FileCheck --check-prefix=BODIES %s
// BODIES: {{^43$}}

// What the header stores is what a walk of the whole translation unit finds.
// RUN: env MALTERLIB_TIDY_CHECK_HEADER_FACTS=1 %clang %{flags} -x objective-c++-header %S/Inputs/plugin-pch-places.h -o %t.dir/compared.pch > %t.dir/compared.txt 2>&1
// RUN: env MALTERLIB_TIDY_CHECK_HEADER_FACTS=1 %clang %{flags} -x objective-c++ -fsyntax-only -include-pch %t.dir/compared.pch %s 2>&1 | FileCheck --check-prefix=FACTS --implicit-check-not=error: %s
// FACTS: the same as the walk of the translation unit

// A header that the checks didn't judge, with -w, or judged with others, stores nothing that a unit would trust: the unit walks it all.
// RUN: %clang %{flags} -w -x objective-c++-header %S/Inputs/plugin-pch-places.h -o %t.dir/unjudged.pch 2>&1 | count 0
// RUN: env MALTERLIB_TIDY_COUNT_HEADER_WALKS=1 %clang %{flags} -x objective-c++ -fsyntax-only -include-pch %t.dir/unjudged.pch %s 2>&1 | FileCheck --check-prefixes=WHOLE %s
// RUN: %clang %{flags} -fplugin-arg-malterlib-checks='-*,malterlib-type-naming' -x objective-c++-header %S/Inputs/plugin-pch-places.h -o %t.dir/other.pch > %t.dir/other.txt 2>&1
// RUN: env MALTERLIB_TIDY_COUNT_HEADER_WALKS=1 %clang %{flags} -x objective-c++ -fsyntax-only -include-pch %t.dir/other.pch %s 2>&1 | FileCheck --check-prefixes=WHOLE %s
// WHOLE: header walk: definitions
// WHOLE: 'm_bDestroyed', the flag of a phase

namespace NPlaces
{
	void fg_Use()
	{
		fg_Inline();
		fg_Static();
		static_assert(fg_Constexpr(0) == 0);
		fg_Friend(CFriend());
		(void)CInitializer();
		(void)CAggregate{1};
		CHeld().m_fHeld();
		fg_Argument();
		g_fVariable();
		fg_Returns()();
		g_fNested();
		CStatic::mcs_fRun();
		FDecltype()();

		TCMember<int>().f_Run();
		TCCompleted<int>().f_Run();
		TCBoth<int>().f_Run();
		fg_Function(1);
		fg_Pending(1);
		fg_Deduced(1);
		(void)fg_CoroutineOf(1);
		fg_FriendOf(TCFriend<int>());
		TCOuter<int>::CInner().f_Run();
		CMemberTemplate().f_Run(1);
		fg_ArgumentOf(1);
		fg_LocalClass(1);
		g_fVariableOf<int>();
		(void)TCStatic<int>::ms_Value;
		TCVirtual<int> Virtual;
		CDestroys Destroys;
		fg_ClosureArgument(1);
		TFAlias<int>()();
		g_fGeneric(1);
		g_fGenericNested(1);
		static_assert(cRequires<int>);
	}
	template struct TCExplicit<int>;

	template <> void fg_Specialized<int>(int) { DWrong; }
	template <> struct TCSpecialized<int> { void f_Run() { DWrong; } };
	template <typename t_CValue> void TCOutOfLine<t_CValue>::f_Run() { DWrong; }
	void fg_UseOutOfLine() { TCOutOfLine<int>().f_Run(); }
	void COutOfLine::f_Run() { DWrong; }
	struct COutOfLine::CInner { void f_Run() { DWrong; } };
	void fg_InUnit() { DHolder(Unit) Holder; }

	struct CApp : CPhaseActor
	{
#define DEnds(d_Name) CBase##d_Name *mp_p##d_Name = nullptr; void f_End##d_Name() { delete mp_p##d_Name; }
		DEnds(Named)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(Function)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(Friend)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(FriendOf)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(Closure)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(Block)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(BlockVariable)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(Method)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(Unit)
		// CHECK-DAG: plugin-pch-places.cpp:[[@LINE-1]]:3: warning: 'm_bDestroyed', the flag of a phase
		DEnds(Plain)
	};
}
