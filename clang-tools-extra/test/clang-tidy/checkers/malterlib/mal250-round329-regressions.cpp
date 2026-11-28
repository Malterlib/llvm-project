// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, stable findings 1 and 2, regressions of round 328 (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
namespace NR329 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
// 1: a root parameter of a reference to a pointer gives the caller's slot's
// value, not a part.
// The declaration is a misuse, credited nowhere (not reported by
// 7424ffa413ed), and the body is no longer accepted as a part.
CEntry *fg_Load(DMibReturnsPart() CEntry *const &_rpSlot) { return _rpSlot; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_rpSlot' is declared to be what 'fg_Load' returns a part of (DMibReturnsPart), but it refers or points to a pointer{{.*}}
CEntry *fg_LoadMutable(DMibReturnsPart() CEntry *&_rpSlot) { return _rpSlot; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_rpSlot' is declared to be what 'fg_LoadMutable' returns a part of (DMibReturnsPart), but it refers or points to a pointer{{.*}}
CEntry *const &fg_Slot(DMibReturnsPart() CEntry *const &_rpSlot) { return _rpSlot; } // C a reference to the slot is a part of it
CEntry *fg_Pointer(DMibReturnsPart() CEntry *_pEntry) { return _pEntry; } // C
struct CStable : CPhaseActor
{
	// The stability credit through it: not credited.
	TCFuture<int> f_Credit()
	{
		CEntry *p = fg_Load(mp_pCurrent);
		co_await fg_Suspend();
		co_return p->m_Value; // C nothing credits fg_Load's result as the actor's data
	}
	// 2: a lambda coroutine capturing `this` judges the fixed path from the
	// type of `this`.
	TCFuture<int> f_Lambda()
	{
		co_return co_await [this]() -> TCFuture<int>
			{
				int const *p = &mp_Fixed[0];
				co_await fg_Suspend();
				co_return *p; // C (reported by 7424ffa413ed)
			}
		();
	}
	DMibSetInConstructor CEntry *mp_pCurrent = nullptr;
	DMibSetInConstructor NR329::TCVector<int> mp_Fixed;
};
