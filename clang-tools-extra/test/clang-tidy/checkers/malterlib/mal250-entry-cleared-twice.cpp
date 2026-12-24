// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A pointer declared cleared with the entries of two collections: the second is reported, as only the first is judged (R298 (c)). W: reported,
// C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; struct CEnt { int m_i; }; using CList = NMib::NContainer::TCMap<int, CEnt>;
struct CFirst { CFirst(CFirst const &) = delete; CFirst &operator = (CFirst const &) = delete; CList mp_L; CList mp_M;
	DMibActorEntryCleared(mp_L) DMibActorEntryCleared(mp_M) CEnt *mp_p = nullptr; // W the second
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_p' is declared to be cleared with the entries of both 'mp_L' and 'mp_M' (DMibActorEntryCleared), but only the first is judged: a removal from 'mp_M' isn't reported; declare a pointer of its own for each
	void f_L() { mp_L.f_Clear(); } // W the first is judged
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void f_M() { mp_M.f_Clear(); } // C known silent: the declaration is reported
	void f_LNull() { mp_L.f_Clear(); mp_p = nullptr; } // C
};
struct CSame { CSame(CSame const &) = delete; CSame &operator = (CSame const &) = delete; CList mp_L;
	DMibActorEntryCleared(mp_L) DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // C the same twice
	void f_L() { mp_L.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
struct CThree { CThree(CThree const &) = delete; CThree &operator = (CThree const &) = delete; CList mp_L; CList mp_M; int mp_n;
	DMibActorEntryCleared(mp_L) DMibActorEntryCleared(mp_n) CEnt *mp_p = nullptr; // W whatever the second is
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_p' is declared to be cleared with the entries of both 'mp_L' and 'mp_n' (DMibActorEntryCleared), but only the first is judged: a removal from 'mp_n' isn't reported; declare a pointer of its own for each
	DMibActorEntryCleared(mp_M) CEnt *mp_q = nullptr; // C one each
};
template <typename T> struct TCTwice { TCTwice(TCTwice const &) = delete; TCTwice &operator = (TCTwice const &) = delete; NMib::NContainer::TCMap<int, T> mp_L; NMib::NContainer::TCMap<int, T> mp_M;
	DMibActorEntryCleared(mp_L) DMibActorEntryCleared(mp_M) T *mp_p = nullptr; // W once, at the pattern
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_p' is declared to be cleared with the entries of both 'mp_L' and 'mp_M' (DMibActorEntryCleared), but only the first is judged: a removal from 'mp_M' isn't reported; declare a pointer of its own for each
	void f_L() { mp_L.f_Clear(); mp_p = nullptr; } // C
};
void fg_Twice(TCTwice<int> &_a, TCTwice<CEnt> &_b) { _a.f_L(); _b.f_L(); }
