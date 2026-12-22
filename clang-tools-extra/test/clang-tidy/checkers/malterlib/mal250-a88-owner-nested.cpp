// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 88 item 2 (the third real-code audit's F12, probes P09 to P12): R5.5's "a lambda that it made" includes
// the lambdas made by that lambda, transitively: the Owner credit follows the fresh key's value into every closure it is
// copied into. Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib;
using namespace NMib::NConcurrency;
using namespace NMib::NContainer;
struct CEntry
{
	int m_Value = 0;
};
void fg_Later(NFunction::TCFunction<void ()> _fLater);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy, Owner) TCMap<NStr::CStr, CEntry> mp_States;
	void f_Nested()
	{
		auto Key = fg_RandomID(mp_States);
		mp_States[Key];
		fg_Later([this, Key] { fg_Later([this, Key] { mp_States.f_Remove(Key); }); }); // W: the key's value, two lambdas deep [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_States' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_States); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	void f_NestedMutable()
	{
		auto Key = fg_RandomID(mp_States);
		mp_States[Key];
		fg_Later([this, Key]() mutable { fg_Later([this, Key] { mp_States.f_Remove(Key); }); }); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_States' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_States); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	void f_NestedCopy()
	{
		auto Key = fg_RandomID(mp_States);
		mp_States[Key];
		fg_Later([this, Key] { auto Copy = Key; fg_Later([this, Copy] { mp_States.f_Remove(Copy); }); }); // W: a copy in the outer lambda [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_States' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_States); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	void f_NestedChanged()
	{
		auto Key = fg_RandomID(mp_States);
		mp_States[Key];
		fg_Later([this, Key]() mutable { Key = "x"; fg_Later([this, Key] { mp_States.f_Remove(Key); }); }); // W: the outer lambda changed the key
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'mp_States' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_States); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
	void f_NestedNotAdded()
	{
		auto Key = fg_RandomID(mp_States);
		fg_Later([this, Key] { fg_Later([this, Key] { mp_States.f_Remove(Key); }); }); // W: no entry added with it
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_States' is declared to lose entries only in Destroy and by the calls that added them, but it loses or moves entries by 'f_Remove' here by the fresh key a closure that can run later captured; declare the variable it captures DMibActorEntryKey(mp_States); that declaration isn't checked: what is given to it must be the key of an entry that this code added (names rule N5)
	}
};
