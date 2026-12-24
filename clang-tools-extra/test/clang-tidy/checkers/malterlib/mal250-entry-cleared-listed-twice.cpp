// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/mal250-listed-twice/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A collection class that the options file lists both as node-stable and as a buffer (R322 (b)): reported once at a pointer declared cleared
// with it, and taken for a buffer. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; struct CEnt { int m_i; };
template <typename t_CData> struct TCStable { DMibRemovesEntries void f_Remove(t_CData *_p); };
template <typename t_CData> struct TCBuffer { t_CData *m_pData; ~TCBuffer(); DMibRemovesEntries void f_Remove(t_CData *_p); };
template <typename t_CData> struct TCBoth { t_CData *m_pData; ~TCBoth(); DMibRemovesEntries void f_Remove(t_CData *_p); };
struct CStable { CStable(CStable const &) = delete; CStable &operator = (CStable const &) = delete; TCStable<CEnt> mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // C
	void f(CEnt *e) { mp_L.f_Remove(e); if (mp_p == e) mp_p = nullptr; } // C
};
struct CBuffer { CBuffer(CBuffer const &) = delete; CBuffer &operator = (CBuffer const &) = delete; TCBuffer<CEnt> mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // C
	void f(CEnt *e) { mp_L.f_Remove(e); if (mp_p == e) mp_p = nullptr; } // W what lies after it moves
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
struct CBoth { CBoth(CBoth const &) = delete; CBoth &operator = (CBoth const &) = delete; TCBoth<CEnt> mp_L;
	DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr; // W listed as both
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_p' is declared to be cleared with the entry of 'mp_L' it points to (DMibActorEntryCleared), but the options file lists the class of 'mp_L', 'TCBoth<CEnt>', both as node-stable (NodeStableContainers) and as a buffer (OwnerTypes); it is taken for a buffer, whose removals and insertions can move every entry
	DMibActorEntryCleared(mp_L) CEnt *mp_q = nullptr; // W each declaration once
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_q' is declared to be cleared with the entry of 'mp_L' it points to (DMibActorEntryCleared), but the options file lists the class of 'mp_L', 'TCBoth<CEnt>', both as node-stable (NodeStableContainers) and as a buffer (OwnerTypes); it is taken for a buffer, whose removals and insertions can move every entry
	void f(CEnt *e) { mp_L.f_Remove(e); if (mp_p == e) mp_p = nullptr; mp_q = nullptr; } // W taken for a buffer
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void g(CEnt *e) { mp_L.f_Remove(e); mp_p = nullptr; mp_q = nullptr; } // C
};
