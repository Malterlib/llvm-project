// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK-DECLARED,CHECK-BOTH --implicit-check-not='warning:' %s
// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs -DCONFLICT 2>&1 | FileCheck --check-prefixes=CHECK-CONFLICT,CHECK-BOTH --implicit-check-not='warning:' %s

// The collection rule with the containers declared by annotations: a member function of a container that declares
// its element (`DMibEntryContainer(Parameter)`, the template parameter) removes, gives, adds or keeps entries as its
// declaration (`DMibRemovesEntries`, `DMibGivesEntry`, `DMibAddsEntry`, `DMibKeepsEntries`) says. A non-const member
// function it doesn't declare, and that the options' lists don't name, is reported where the collection's phases
// don't allow a removal. An annotation and the lists that disagree are a configuration error, reported at the
// declaration.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;

template <typename t_CValue>
struct DMibEntryContainer(t_CValue) TCPool
{
	DMibAddsEntry t_CValue &f_Put();
	DMibRemovesEntries void f_Drain();
	DMibKeepsEntries void f_Reserve(int _n);
	void f_Undeclared();
#ifdef CONFLICT
	// The lists' RemovingMethods match `f_Clear*`: declared to keep, a conflict.
	DMibKeepsEntries void f_ClearCache();
	// CHECK-CONFLICT: :[[@LINE-1]]:{{[0-9]+}}: warning: 'f_ClearCache' is declared DMibKeepsEntries, but the options' lists say it removes entries; a declaration and the lists must agree (a configuration error)
#endif
};

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	DMibActorEntries(Destroy) TCPool<int> mp_Pool;

	void f_Normal()
	{
		mp_Items[1] = 2;
		(void)mp_Items.f_FindEqual(1);
		mp_Items.f_Remove(1);
		// CHECK-BOTH: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here
		auto It = mp_Items.f_GetIterator();
		It.f_Remove();
		// CHECK-BOTH: :[[@LINE-1]]:3: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here
		mp_Pool.f_Put() = 1;
		mp_Pool.f_Reserve(4);
		mp_Pool.f_Drain();
		// CHECK-BOTH: :[[@LINE-1]]:3: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Drain' here
		mp_Pool.f_Undeclared();
		// CHECK-DECLARED: :[[@LINE-1]]:3: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Undeclared' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases
		// CHECK-CONFLICT: :[[@LINE-2]]:3: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_Undeclared' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases
#ifdef CONFLICT
		mp_Pool.f_ClearCache();
#endif
	}

	DMibActorPhase(Destroy) void fp_Clean()
	{
		mp_Items.f_Clear();
		mp_Pool.f_Drain();
		mp_Pool.f_Undeclared();
	}
};
