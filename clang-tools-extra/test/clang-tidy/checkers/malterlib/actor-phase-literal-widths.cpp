// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fms-extensions -fsigned-char

// Microsoft's sized literals as constant indices: `0i128` is 128 bits wide
// and `0` 32, and `0xFFi8` is a signed char, -1. Two indices name the same
// element when their numbers are equal.

#include "malterlib-actor-phase.h"

struct CIndexedState
{
	DMibActorEntries(Owner) TCMap<CStr, int> m_Items;
};

struct CApp : CDistributedAppActor
{
	CIndexedState *m_pStates;

	void f_WideFirst()
	{
		auto Key = fg_RandomID(m_pStates[0i128].m_Items);
		m_pStates[0i128].m_Items[Key];
		m_pStates[0].m_Items.f_Remove(Key);
	}

	void f_WideSecond()
	{
		auto Key = fg_RandomID(m_pStates[0].m_Items);
		m_pStates[0].m_Items[Key];
		m_pStates[0i128].m_Items.f_Remove(Key);
	}

	void f_SameNegative()
	{
		auto Key = fg_RandomID(m_pStates[0xFFFFi16].m_Items);
		m_pStates[0xFFFFi16].m_Items[Key];
		m_pStates[0xFFFFFFFFi32].m_Items.f_Remove(Key);
// The phase rows credit a fresh key's removal only of the one place the solver has (Assignment 66 item 2, the
// coordinator's decision): a constant offset past 0 into what a pointer points to is that element, whatever its width
// (below); one before it is no one place.
// CHECK-MESSAGES: :[[@LINE-4]]:3: warning: 'm_Items' is declared to never lose entries and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Items) (names rule N5)
		auto Key1 = fg_RandomID(m_pStates[1i64].m_Items);
		m_pStates[1i64].m_Items[Key1];
		m_pStates[1i8].m_Items.f_Remove(Key1); // W [switch R3 section 5 / D3]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to never lose entries and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Items) (names rule N5)
	}

	void f_NegativeIsNotUnsigned()
	{
		auto Key = fg_RandomID(m_pStates[0xFFi8].m_Items);
		m_pStates[0xFFi8].m_Items[Key];
		m_pStates[255].m_Items.f_Remove(Key);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Items' is declared to never lose entries and by the calls that added them, but it loses or moves entries by 'f_Remove' here by a key that isn't proven the fresh key this call added the entry by; declare the key where it crosses a boundary DMibActorEntryKey(m_Items) (names rule N5)
	}
};
