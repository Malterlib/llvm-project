// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 348: the declaration-only variant of mal250-round326-thread-local.cpp (every body of a
// function declared DMibReturnsPart removed), pinned: the annotation alone
// supplies the answer there.
// Round 326, thread-local findings 2 and 5 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
CPlain *g_pKept;
CPlain g_Shared;
DMibReturnsThreadLocal CPlain &fg_Counter();

// 2: DMibReturnsPart on top of the walk from before this work: what the body
// gives back of another argument is still told.
CPlain *fg_PickPart(DMibReturnsPart() CPlain *_pA, CPlain *_pB) ;
CPlain *fg_PickTwin(CPlain *_pA, CPlain *_pB) { return _pB; }
void fg_Pick()
{
	g_pKept = fg_PickPart(&g_Shared, &fg_Counter()); // W (not reported by 6d2991ef8181)
	g_pKept = fg_PickTwin(&g_Shared, &fg_Counter()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pKept', which can outlive the {{.*}}
	g_pKept = fg_PickPart(&fg_Counter(), &g_Shared); // W by the part
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pKept', which can outlive the {{.*}}
}

// 5: D, a conditional, a comma and a recognised move of tracked locals.
DMibReturnsThreadLocal CPlain *fg_Conditional(bool _b)
{
	CPlain *p = &fg_Counter();
	CPlain *q = &fg_Counter();
	return _b ? p : q; // C (reported by 6d2991ef8181)
}
DMibReturnsThreadLocal CPlain *fg_Comma()
{
	CPlain *p = &fg_Counter();
	return (void(), p); // C (reported by 6d2991ef8181)
}
DMibReturnsThreadLocal CPlain *fg_Moved()
{
	CPlain *p = &fg_Counter();
	return NMib::fg_Move(p); // C
}
DMibReturnsThreadLocal CPlain *fg_Mixed(bool _b)
{
	CPlain *p = &fg_Counter();
	CPlain *q = &g_Shared;
	return _b ? p : q; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Mixed' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
}
