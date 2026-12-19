// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 86 item 1 (M9 of the tenth review, the coordinator's design A): an entry's key that a function of the
// lists' kind `key` gives (the framework's TCMap::f_FindSmallestKey, f_FindLargestKey, f_FindAnyKey) through a non-const pointer is
// a view of the collection's representation: changing a key in place breaks the collection's order. A write through
// it is a change (R1.5), a keeping or a giving of it a hand-out. Through const it is a read. The value of an entry
// stays an entry (T2, L7). W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CSubscription { int m_Value = 0; };
using CSubs = TCMap<CStr, CSubscription>;
using CInts = TCMap<int, int>;
void fg_TakeStr(CStr &_Str);
void fg_ReadStr(CStr const &_Str);
void fg_TakeInt(int &_Value);
struct CServer : CPhaseActor
{
	DMibActorEntries(Destroy) CSubs mp_Subs;
	DMibActorEntries(Destroy) CInts mp_Ints;
	CStr *mp_pKey = nullptr;
	CStr const *mp_pConstKey = nullptr;
	int *mp_pValue = nullptr;
	DMibActorEntryCleared(mp_Ints) int *mp_pCleared = nullptr;

	// The key written, kept, given by non-const reference: changes and hand-outs.
	void f_W1() { *mp_Subs.f_FindSmallestKey() = "x"; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Subs' is declared to lose entries only in Destroy, but it has a changeable key of it changed here without the authority of those phases on its own object (names rule N1c)
	void f_W2() { *mp_Ints.f_FindSmallestKey() = 3; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Ints' is declared to lose entries only in Destroy, but it has a changeable key of it written here without the authority of those phases on its own object (names rule N1c)
	void f_W3() { CStr *p = mp_Subs.f_FindSmallestKey(); *p = "x"; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_Subs' is declared to lose entries only in Destroy, but it has a changeable key of it changed here without the authority of those phases on its own object (names rule N1c)
	void f_W4() { fg_TakeStr(*mp_Subs.f_FindSmallestKey()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Subs' is declared to lose entries only in Destroy, but it gives a changeable key of it away here without the authority of those phases on its own object (names rule N1c)
	void f_W5() { mp_pKey = mp_Subs.f_FindSmallestKey(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Subs' is declared to lose entries only in Destroy, but it gives a changeable key of it away here without the authority of those phases on its own object (names rule N1c)
	void f_W6() { (*mp_Ints.f_FindSmallestKey())++; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Ints' is declared to lose entries only in Destroy, but it has a changeable key of it written here without the authority of those phases on its own object (names rule N1c)
	void f_W7() { mp_pCleared = mp_Ints.f_FindSmallestKey(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_Ints' is declared to lose entries only in Destroy, but it gives a changeable key of it away here without the authority of those phases on its own object (names rule N1c)
	CStr *f_W8() { return mp_Subs.f_FindSmallestKey(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Subs' is declared to lose entries only in Destroy, but it gives a changeable key of it away here without the authority of those phases on its own object (names rule N1c)

	// Read through const: no view.
	void f_C1() { fg_ReadStr(*mp_Subs.f_FindSmallestKey()); } // C
	void f_C2() { CStr Copy = *mp_Subs.f_FindSmallestKey(); (void)Copy; } // C
	void f_C3() { mp_pConstKey = mp_Subs.f_FindSmallestKey(); } // C
	void f_C4() { mp_pConstKey = static_cast<CSubs const &>(mp_Subs).f_FindSmallestKey(); } // C

	// The value of an entry stays an entry (T2, L7): no view of the collection.
	void f_C5() { *mp_Ints.f_FindEqual(1) = 3; } // C
	void f_C6() { mp_pValue = mp_Ints.f_FindEqual(1); } // C
	void f_C7() { fg_TakeInt(*mp_Ints.f_FindEqual(1)); } // C
	void f_C8() { mp_pCleared = mp_Ints.f_FindEqual(1); } // C

	// In a function of the phases: as the collection itself.
	DMibActorPhase(Destroy) void f_C9() { *mp_Subs.f_FindSmallestKey() = "x"; } // C
	DMibActorPhase(Destroy) void f_C10() { fg_TakeStr(*mp_Subs.f_FindSmallestKey()); } // C

	// A map of collections: its key is the outer map's, as of a plain map; an inner collection's key is an entry's
	// value (L5).
	DMibActorEntries(Destroy) TCMap<CStr, CSubs> mp_Nested;
	void f_W9() { *mp_Nested.f_FindSmallestKey() = "x"; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Nested' is declared to lose entries only in Destroy, but it has a changeable key of it changed here without the authority of those phases on its own object (names rule N1c)
	void f_C11() { *mp_Nested.f_FindEqual("a")->f_FindSmallestKey() = "x"; } // C
};
