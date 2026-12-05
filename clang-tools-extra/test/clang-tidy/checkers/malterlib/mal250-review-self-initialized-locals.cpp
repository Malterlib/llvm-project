// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A local made from itself (`T *p = p;`, which clang accepts with a warning, and clangd sees mid-edit): three walks
// of the rules followed its one store or maker back to itself without end, and the stack overflowed (pointerPath and
// partHandle on Linux, release and assertions builds). Each follows a local only once per walk now, as entryOrigin
// does; what such a local holds is not proven.
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NP
{
	template <typename T> struct TCPool { T *f_GetFirst(); };
}
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	// pointerPath: the holder of the member stored into, through a local made from itself.
	void f_Reset() { CApp *pThis = pThis; pThis->m_pCurrent = nullptr; }
	// slotPointer: a local reference bound to itself.
	void f_Load() { CEntry *&r = r; m_pCurrent = r; }
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is giv{{.*}}
};
struct CPlain { int m_X; };
struct CIterator { CPlain &operator * () const; CIterator(CIterator const &); CIterator(CPlain *); };
// partHandle: a handle copied from itself.
DMibReturnsPart() CPlain &fg_PartOf(DMibReturnsPart() CPlain *_p) { CIterator It = It; return *It; }
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'fg_PartOf' is declared to return a part of the object it is called on (DMibReturnsPart), but it{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:95: warning: 'fg_PartOf' is declared to return a part of what it is given (DMibReturnsPart), but what it retu{{.*}}
