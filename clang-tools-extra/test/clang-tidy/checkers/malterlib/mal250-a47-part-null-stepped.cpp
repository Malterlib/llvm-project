// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 47 item 2 (the generator's oracle corrected, side-oracle/EARLY-tl-part.md shape (a); CONTRACTS.md §2.9 (2)):
// a `DMibReturnsPart` function returns null or a part; a null pointer stepped by a number is neither. The step of a
// pointer that may be null there is reported: null spelled through a cast, a conditional or GNU `?:` with a null arm, a
// throw arm, a reference-extended temporary, a local, a branch on which it stays null. Which stores reach the step is
// the reaching-stores pass's (a local first set to null and then to a part on every way is that part). The twins stay
// clean as before: null returned unstepped, a part stepped, a root pointer parameter stepped, null stepped by zero (no
// step), a loop stepping an element.
#include "malterlib-actor-phase.h"
namespace NNullStepped
{
	struct CPlain { int m_Value; };
	struct CBoxP { CPlain m_Plain; CPlain m_Array[4]; };
	bool fg_B();

	// The early file's smallest program: null through a cast to `void *` and back, stepped by one.
	CPlain *fWVoidCast(DMibReturnsPart() CBoxP *_r, CBoxP *_o) { CPlain *pLocal = static_cast<CPlain *>((void *)0); ++pLocal; return pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'fWVoidCast' is declared to return a part of what it is give{{.*}}
	CPlain *fWNull(DMibReturnsPart() CBoxP *_r) { CPlain *pLocal = nullptr; ++pLocal; return pLocal; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'fWNull' is declared to return a part of what it is given (D{{.*}}
	CPlain *fWNullPlusOne(DMibReturnsPart() CBoxP *_r) { return static_cast<CPlain *>(nullptr) + 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'fWNullPlusOne' is declared to return a part of what it is g{{.*}}
	CPlain *fWConditionalNull(DMibReturnsPart() CBoxP *_r) { CPlain *p = fg_B() ? &_r->m_Array[1] : nullptr; ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'fWConditionalNull' is declared to return a part of what it {{.*}}
	CPlain *fWGnuConditional(DMibReturnsPart() CBoxP *_r) { CPlain *p = nullptr ?: nullptr; ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'fWGnuConditional' is declared to return a part of what it i{{.*}}
	CPlain *fWThrowArm(DMibReturnsPart() CBoxP *_r) { CPlain *p = fg_B() ? nullptr : throw 1; ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'fWThrowArm' is declared to return a part of what it is give{{.*}}
	CPlain *fWExtendedTemporary(DMibReturnsPart() CBoxP *_r) { CPlain *const &r = nullptr; CPlain *p = r; ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'fWExtendedTemporary' is declared to return a part of what i{{.*}}
	CPlain *fWOneBranch(DMibReturnsPart() CBoxP *_r) { CPlain *p = nullptr; if (fg_B()) p = &_r->m_Array[1]; ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'fWOneBranch' is declared to return a part of what it is giv{{.*}}
	CPlain *fWChain(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; CPlain *pLocal = nullptr; ++pLocal; pT0 = pLocal; return {pT0}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'fWChain' is declared to return a part of what it is given ({{.*}}
	CPlain *fWStepZeroThenOne(DMibReturnsPart() CBoxP *_r) { CPlain *p = nullptr; CPlain *q = p + 0; ++q; return q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'fWStepZeroThenOne' is declared to return a part of what it {{.*}}

	CPlain *fWAddressOfDereference(DMibReturnsPart() CBoxP *_r) { CPlain *p = &*static_cast<CPlain *>((void *)0); ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'fWAddressOfDereference' is declared to return a part of wha{{.*}}
	CPlain *fWReferenceLocal(DMibReturnsPart() CBoxP *_r) { CPlain &r = *static_cast<CPlain *>((void *)0); CPlain *p = &r; ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: 'fWReferenceLocal' is declared to return a part of what it i{{.*}}

	CPlain *fCNull(DMibReturnsPart() CBoxP *_r) { CPlain *pLocal = nullptr; return pLocal; } // C
	CPlain *fCNullDirect(DMibReturnsPart() CBoxP *_r) { return nullptr; } // C
	CPlain *fCNullVoidCast(DMibReturnsPart() CBoxP *_r) { CPlain *pLocal = static_cast<CPlain *>((void *)0); return pLocal; } // C
	CPlain *fCPartStepped(DMibReturnsPart() CBoxP *_r) { CPlain *p = &_r->m_Array[0]; ++p; return p; } // C
	CPlain *fCReassigned(DMibReturnsPart() CBoxP *_r) { CPlain *pT0 = nullptr; pT0 = &_r->m_Array[1]; CPlain *pLocal = pT0; ++pLocal; return pLocal; } // C
	CPlain *fCBothBranches(DMibReturnsPart() CBoxP *_r) { CPlain *p = nullptr; if (fg_B()) p = &_r->m_Array[1]; else p = &_r->m_Array[2]; ++p; return p; } // C
	CPlain *fCParameterStepped(DMibReturnsPart() CPlain *_p) { return _p + 1; } // C
	CPlain *fCNullZero(DMibReturnsPart() CBoxP *_r) { CPlain *p = nullptr; return p + 0; } // C
	CPlain *fCGnuConditional(DMibReturnsPart() CBoxP *_r) { CPlain *p = &_r->m_Array[1] ?: nullptr; ++p; return p; } // C a GNU ?: gives null only when its first arm is
	CPlain *fCLoop(DMibReturnsPart() CBoxP *_r) { CPlain *p = &_r->m_Array[0]; for (int i = 0; i < 2; ++i) ++p; return p; } // C
}
