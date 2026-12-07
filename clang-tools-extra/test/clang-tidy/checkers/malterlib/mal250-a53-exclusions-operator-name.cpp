// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null > %t.list.txt && FileCheck --input-file=%t.list.txt %s --implicit-check-not=view-consumed

// The credit review's item (a): under `DebugExclusions: list`, a view consumed on the spot is listed with the name of
// the declaration it is of; of an operator or a conversion function, which has no identifier, its declaration name
// (`getName` asserts on it in an assertions build, and gives an empty name in a release one).
#include "malterlib-actor-phase.h"

struct CEntry
{
	int m_Value = 0;
};

struct CApp : CActor
{
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
	DMibActorEntriesOf(mp_Items) CEntry *operator () ();
	DMibActorEntriesOf(mp_Items) CEntry *f_Named();

	void f_Discard()
	{
		(void)&CApp::operator();
// CHECK-DAG: view-consumed discarded {{.*}}mal250-a53-exclusions-operator-name.cpp:[[@LINE-1]]:10 'operator()'
		(void)&CApp::f_Named;
// CHECK-DAG: view-consumed discarded {{.*}}mal250-a53-exclusions-operator-name.cpp:[[@LINE-1]]:10 'f_Named'
	}
};
