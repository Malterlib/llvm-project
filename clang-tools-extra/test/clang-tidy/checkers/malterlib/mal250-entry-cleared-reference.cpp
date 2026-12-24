// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A pointer declared cleared with a member that is a reference: the collection is another object's, whose removals don't know the pointer. The
// annotation was lost without a word; it is reported at the declaration (R322 (b)). W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; struct CEnt { int m_i; }; using CMap = NMib::NContainer::TCMap<int, CEnt>; using CMapRef = CMap &;
struct COwn { COwn(COwn const &) = delete; COwn &operator = (COwn const &) = delete; CMap mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // C its own
	void f() { mp_L.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
struct CRef { CRef(CRef const &) = delete; CMap &mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // W a reference
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_p' is declared to be cleared with the entry of 'mp_L' it points to (DMibActorEntryCleared), but that member is a reference, and what removes entries from the collection it names doesn't know this pointer; it credits nothing
	void f() { mp_L.f_Clear(); } // C the declaration is reported
};
struct CRefAlias { CRefAlias(CRefAlias const &) = delete; CMapRef mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // W by an alias
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_p' is declared to be cleared with the entry of 'mp_L' it points to (DMibActorEntryCleared), but that member is a reference, and what removes entries from the collection it names doesn't know this pointer; it credits nothing
};
struct CRefConst { CRefConst(CRefConst const &) = delete; CMap const &mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_p' is declared to be cleared with the entry of 'mp_L' it points to (DMibActorEntryCleared), but that member is a reference, and what removes entries from the collection it names doesn't know this pointer; it credits nothing
};
struct CRefRight { CRefRight(CRefRight const &) = delete; CMap &&mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // W an rvalue reference
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_p' is declared to be cleared with the entry of 'mp_L' it points to (DMibActorEntryCleared), but that member is a reference, and what removes entries from the collection it names doesn't know this pointer; it credits nothing
};
struct CPointer { CPointer(CPointer const &) = delete; CMap *mp_pL;
	DMibActorEntryCleared(mp_pL) CEnt *mp_p = nullptr; // W a pointer, as before
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_p' is declared to be cleared with the entry of 'mp_pL' it points to (DMibActorEntryCleared), but its type doesn't point to an element of that member; it credits nothing
};
template <typename T> struct TCRef { TCRef(TCRef const &) = delete; TCRef &operator = (TCRef const &) = delete; T mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // W once, of the instantiation that is a reference
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_p' is declared to be cleared with the entry of 'mp_L' it points to (DMibActorEntryCleared), but that member is a reference, and what removes entries from the collection it names doesn't know this pointer; it credits nothing
};
void fg_Ref(TCRef<CMap> &_a, TCRef<CMap &> &_b) { (void)_a.mp_p; (void)_b.mp_p; }
