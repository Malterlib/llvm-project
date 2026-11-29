// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 329, stable findings 1 and 2, regressions of round 328 (lines marked
// // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
namespace NR329 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
// 1: a root parameter of a reference to a pointer gives the caller's slot's
// value, not a part.
// The body is no longer accepted as a part. Since round 344 the declaration
// isn't a misuse: its result is the value the slot holds (returnsLoadedPart),
// judged as a load of the argument; the load returned is still refused.
CEntry *fg_Load(DMibReturnsPart() CEntry *const &_rpSlot) { return _rpSlot; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'fg_Load' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
CEntry *fg_LoadMutable(DMibReturnsPart() CEntry *&_rpSlot) { return _rpSlot; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'fg_LoadMutable' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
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
