// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 36 (the decision on the a-launder stop of fix list 4's item 7, design (a)): a builtin the lowering knows as
// giving its argument back (`__builtin_launder`, `__builtin_assume_aligned`) writes nothing through what it is given, as
// a recognised move or forward doesn't: given a pointer derived from the parameter, it is not a store where the caller
// can read it. What it gives back is still the argument: returned or stored in memory, reported. OLD: no old engine
// for this annotation (nothing reported).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
namespace NLaunder
{
	struct CPlain { int m_Value; };
	struct CKey { CPlain m_Plain; };
	CPlain g_Shared;
	CPlain *g_pKept;
	// Kept only in locals: clean.
	CPlain *fC1(DMibNotGivenBack CKey *_k) { CPlain *p = __builtin_launder(&_k->m_Plain); CPlain *q = nullptr; q = p; (void)q; return &g_Shared; } // C
	CPlain *fC2(DMibNotGivenBack CKey *_k) { CPlain *p = static_cast<CPlain *>(__builtin_assume_aligned(&_k->m_Plain, 4)); (void)p; return &g_Shared; } // C
	// Returned or stored where it can be read after the call: reported, where it is returned or stored.
	CPlain *fW1(DMibNotGivenBack CKey *_k) { return __builtin_launder(&_k->m_Plain); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'fW1' is declared not to give back what '_k' is given (DMibNotGivenBack), but what it returns here m{{.*}}
	CPlain *fW2(DMibNotGivenBack CKey *_k) { CPlain *p = __builtin_launder(&_k->m_Plain); return p; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:95: warning: 'fW2' is declared not to give back what '_k' is given (DMibNotGivenBack), but what it returns here m{{.*}}
	CPlain *fW3(DMibNotGivenBack CKey *_k) { g_pKept = __builtin_launder(&_k->m_Plain); return &g_Shared; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:53: warning: 'fW3' is declared not to give back what '_k' is given (DMibNotGivenBack), but here it may store that{{.*}}
	CPlain *fW4(DMibNotGivenBack CKey *_k) { return static_cast<CPlain *>(__builtin_assume_aligned(&_k->m_Plain, 4)); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'fW4' is declared not to give back what '_k' is given (DMibNotGivenBack), but what it returns here m{{.*}}
}
