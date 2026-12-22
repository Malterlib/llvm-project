// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// D17: a non-const member function of a collection that neither a declaration nor a list classifies needs authority
// (2(a)), also on a LISTED container (NodeStableContainers), whatever its result is and also when the result is
// discarded: the by-name default "harmless" is gone. A const member function keeps the entries; one a list names (an
// entry giving, an adding, a removing one), or a declaration (DMibKeepsEntries), is classified. The report says what to
// do: declare it, list it, or call it in the phases. W: reported, C: clean.
#include "malterlib-actor-phase.h"
namespace NUnclassified
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue *f_Unlisted();
		void f_Poke();
		int f_Count() const;
		DMibKeepsEntries int f_Declared();
		bool f_Remove(t_CKey const &_Key);
	};
}
int *g_pKept = nullptr;
struct CApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) NUnclassified::TCMap<int, int> mp_M;
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> mp_L;

	void f_Kept() { g_pKept = mp_M.f_Unlisted(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Unlisted' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
	void f_Written() { *mp_M.f_Unlisted() = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Unlisted' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
	void f_Discarded() { (void)mp_M.f_Unlisted(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Unlisted' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
	void f_Poke() { mp_M.f_Poke(); } // W: a function with no result
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Poke' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
	void f_ViaRef() { auto &rM = mp_M; rM.f_Poke(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Poke' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
	void f_Const() { (void)mp_M.f_Count(); } // C: a const function keeps the entries
	void f_Declared() { (void)mp_M.f_Declared(); } // C: declared to keep them
	void f_Listed() { (void)mp_L.f_FindEqual(1); } // C: an entry giving function the lists name (the framework's)
	void f_Removing() { mp_M.f_Remove(1); } // W: a removing name
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void fp_InPhase()
	{
		g_pKept = mp_M.f_Unlisted(); // C
		mp_M.f_Poke(); // C
	}
};
