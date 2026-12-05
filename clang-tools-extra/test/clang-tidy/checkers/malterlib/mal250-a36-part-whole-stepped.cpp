// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Fix list 4 of Assignment 35, item 2 (the remote depth-two run of 95eb667e45cd, crash/r-part.cpp; CONTRACTS.md §2.9:
// stepping a pointer that names a whole object proves nothing): "names a whole object" survives each spelling the
// lowering normalizes before the step: a conditional (also with a throw arm, a GNU `?:`), a reference-extended
// temporary, a reference local, `&*`, `__builtin_addressof`, a reference cast. Both engines pinned: every W is reported by
// the new engine (fW1 and the throw-arm forms by the old engine too, which is silent on the others); the C functions
// step an element inside its array: clean in the new engine (the old engine reports some of them through its spellings:
// the throw arm, a reference local, a conditional with null stepped by zero, the GNU `?:`).
#include "malterlib-actor-phase.h"
namespace NWhole
{
	struct CPlain { int m_Value; };
	struct CBoxP { CPlain m_Plain; CPlain m_Array[4]; };
	bool fg_B();
	void fg_Nop();
	// The remote run's programs (crash/r-part.cpp): fW1 was reported by the old engine only, fW2 to fW4 by neither.
	CPlain *fW0(DMibReturnsPart() CBoxP *_r) { CPlain *q = &_r->m_Plain; ++q; return q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:83: warning: 'fW0' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:83: warning: 'fW0' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	CPlain *fW1(DMibReturnsPart() CBoxP *_r) { CPlain *p = fg_B() ? &_r->m_Plain : throw 1; CPlain *q = p; ++q; return q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:117: warning: 'fW1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:117: warning: 'fW1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	CPlain *fW2(DMibReturnsPart() CBoxP *_r) { CPlain *p = fg_B() ? &_r->m_Plain : &_r->m_Plain; CPlain *q = p; ++q; return q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:122: warning: 'fW2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	CPlain *fW3(DMibReturnsPart() CBoxP *_r) { CPlain *const &r = &_r->m_Plain; CPlain *q = r; ++q; return q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:105: warning: 'fW3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	CPlain *fW4(DMibReturnsPart() CBoxP *_r) { CPlain *p = fg_B() ? &_r->m_Plain : &_r->m_Plain; return p + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:102: warning: 'fW4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	CPlain *fW5(DMibReturnsPart() CBoxP *_r) { return &_r->m_Plain + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:52: warning: 'fW5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:52: warning: 'fW5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	CPlain *fW6(DMibReturnsPart() CBoxP *_r) { CPlain *p = &_r->m_Plain ?: nullptr; CPlain *q = p; ++q; return q; } // W a GNU ?:
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:109: warning: 'fW6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:109: warning: 'fW6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	CPlain *fC6(DMibReturnsPart() CBoxP *_r) { CPlain *p = &_r->m_Array[1] ?: nullptr; CPlain *q = p; ++q; return q; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:112: warning: 'fC6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here m{{.*}}
	// Each spelling, then a step of one through a local and a step of zero: of a whole member (W), of an element (C: it
	// stays in its array; the old engine reports the throw arm and the step of zero through a reference local, its
	// spellings).
	CPlain *fWConditionalSameStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Plain : &_r->m_Plain; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:172: warning: 'fWConditionalSameStepped' is declared to return a part of what it is given (DMibReturnsPart), but w{{.*}}
	CPlain *fWConditionalSameZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Plain : &_r->m_Plain; return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:137: warning: 'fWConditionalSameZero' is declared to return a part of what it is given (DMibReturnsPart), but what{{.*}}
	CPlain *fWConditionalNullStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Plain : nullptr; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:167: warning: 'fWConditionalNullStepped' is declared to return a part of what it is given (DMibReturnsPart), but w{{.*}}
	CPlain *fWConditionalNullZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Plain : nullptr; return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:132: warning: 'fWConditionalNullZero' is declared to return a part of what it is given (DMibReturnsPart), but what{{.*}}
	CPlain *fWThrowArmStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Plain : throw 1; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:160: warning: 'fWThrowArmStepped' is declared to return a part of what it is given (DMibReturnsPart), but what it {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:160: warning: 'fWThrowArmStepped' is declared to return a part of what it is given (DMibReturnsPart), but what it {{.*}}
	CPlain *fWThrowArmZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Plain : throw 1; return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:125: warning: 'fWThrowArmZero' is declared to return a part of what it is given (DMibReturnsPart), but what it ret{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:125: warning: 'fWThrowArmZero' is declared to return a part of what it is given (DMibReturnsPart), but what it ret{{.*}}
	CPlain *fWExtendedTemporaryStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *const &rLocal = &_r->m_Plain; pT0 = rLocal; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:182: warning: 'fWExtendedTemporaryStepped' is declared to return a part of what it is given (DMibReturnsPart), but{{.*}}
	CPlain *fWExtendedTemporaryZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *const &rLocal = &_r->m_Plain; pT0 = rLocal; return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:147: warning: 'fWExtendedTemporaryZero' is declared to return a part of what it is given (DMibReturnsPart), but wh{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:147: warning: 'fWExtendedTemporaryZero' is declared to return a part of what it is given (DMibReturnsPart), but wh{{.*}}
	CPlain *fWReferenceLocalStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain &rLocal = *&_r->m_Plain; pT0 = &rLocal; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:174: warning: 'fWReferenceLocalStepped' is declared to return a part of what it is given (DMibReturnsPart), but wh{{.*}}
	CPlain *fWReferenceLocalZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain &rLocal = *&_r->m_Plain; pT0 = &rLocal; return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:139: warning: 'fWReferenceLocalZero' is declared to return a part of what it is given (DMibReturnsPart), but what {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:139: warning: 'fWReferenceLocalZero' is declared to return a part of what it is given (DMibReturnsPart), but what {{.*}}
	CPlain *fWAddressOfDereferenceStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &*&_r->m_Plain; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:155: warning: 'fWAddressOfDereferenceStepped' is declared to return a part of what it is given (DMibReturnsPart), {{.*}}
	CPlain *fWAddressOfDereferenceZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &*&_r->m_Plain; return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:120: warning: 'fWAddressOfDereferenceZero' is declared to return a part of what it is given (DMibReturnsPart), but{{.*}}
	CPlain *fWAddressofStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = __builtin_addressof(*&_r->m_Plain); CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:164: warning: 'fWAddressofStepped' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
	CPlain *fWAddressofZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = __builtin_addressof(*&_r->m_Plain); return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:129: warning: 'fWAddressofZero' is declared to return a part of what it is given (DMibReturnsPart), but what it re{{.*}}
	CPlain *fWReferenceCastStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &reinterpret_cast<CPlain &>(*&_r->m_Plain); CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:176: warning: 'fWReferenceCastStepped' is declared to return a part of what it is given (DMibReturnsPart), but wha{{.*}}
	CPlain *fWReferenceCastZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &reinterpret_cast<CPlain &>(*&_r->m_Plain); return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:141: warning: 'fWReferenceCastZero' is declared to return a part of what it is given (DMibReturnsPart), but what i{{.*}}
	CPlain *fWCommaStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = (fg_Nop(), &_r->m_Plain); CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:150: warning: 'fWCommaStepped' is declared to return a part of what it is given (DMibReturnsPart), but what it ret{{.*}}
	CPlain *fWCommaZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = (fg_Nop(), &_r->m_Plain); return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:115: warning: 'fWCommaZero' is declared to return a part of what it is given (DMibReturnsPart), but what it return{{.*}}
	CPlain *fWLocalChainStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *pA = &_r->m_Plain; CPlain *pB = pA; pT0 = pB; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:177: warning: 'fWLocalChainStepped' is declared to return a part of what it is given (DMibReturnsPart), but what i{{.*}}
	CPlain *fWLocalChainZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *pA = &_r->m_Plain; CPlain *pB = pA; pT0 = pB; return pT0 + 0; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:142: warning: 'fWLocalChainZero' is declared to return a part of what it is given (DMibReturnsPart), but what it r{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:142: warning: 'fWLocalChainZero' is declared to return a part of what it is given (DMibReturnsPart), but what it r{{.*}}
	CPlain *fCConditionalSameStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Array[1] : &_r->m_Array[1]; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCConditionalSameZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Array[1] : &_r->m_Array[1]; return pT0 + 0; } // C
	CPlain *fCConditionalNullStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Array[1] : nullptr; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // W (Assignment 47 item 2, the owner's decision: null is stepped on the way the condition is false; was C)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:170: warning: 'fCConditionalNullStepped' is declared to return a part of what it is given (DMibReturnsPart), but w{{.*}}
	CPlain *fCConditionalNullZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Array[1] : nullptr; return pT0 + 0; } // C
	CPlain *fCThrowArmStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Array[1] : throw 1; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:163: warning: 'fCThrowArmStepped' is declared to return a part of what it is given (DMibReturnsPart), but what it {{.*}}
	CPlain *fCThrowArmZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = fg_B() ? &_r->m_Array[1] : throw 1; return pT0 + 0; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:128: warning: 'fCThrowArmZero' is declared to return a part of what it is given (DMibReturnsPart), but what it ret{{.*}}
	CPlain *fCExtendedTemporaryStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *const &rLocal = &_r->m_Array[1]; pT0 = rLocal; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCExtendedTemporaryZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *const &rLocal = &_r->m_Array[1]; pT0 = rLocal; return pT0 + 0; } // C
	CPlain *fCReferenceLocalStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain &rLocal = *&_r->m_Array[1]; pT0 = &rLocal; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCReferenceLocalZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain &rLocal = *&_r->m_Array[1]; pT0 = &rLocal; return pT0 + 0; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:142: warning: 'fCReferenceLocalZero' is declared to return a part of what it is given (DMibReturnsPart), but what {{.*}}
	CPlain *fCAddressOfDereferenceStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &*&_r->m_Array[1]; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCAddressOfDereferenceZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &*&_r->m_Array[1]; return pT0 + 0; } // C
	CPlain *fCAddressofStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = __builtin_addressof(*&_r->m_Array[1]); CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCAddressofZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = __builtin_addressof(*&_r->m_Array[1]); return pT0 + 0; } // C
	CPlain *fCReferenceCastStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &reinterpret_cast<CPlain &>(*&_r->m_Array[1]); CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCReferenceCastZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &reinterpret_cast<CPlain &>(*&_r->m_Array[1]); return pT0 + 0; } // C
	CPlain *fCCommaStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = (fg_Nop(), &_r->m_Array[1]); CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCCommaZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = (fg_Nop(), &_r->m_Array[1]); return pT0 + 0; } // C
	CPlain *fCLocalChainStepped(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *pA = &_r->m_Array[1]; CPlain *pB = pA; pT0 = pB; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCLocalChainZero(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *pA = &_r->m_Array[1]; CPlain *pB = pA; pT0 = pB; return pT0 + 0; } // C
}
