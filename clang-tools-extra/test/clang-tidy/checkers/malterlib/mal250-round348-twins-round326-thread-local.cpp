// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain

// Round 348: the twins of mal250-round326-thread-local.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
// Round 326, thread-local findings 2 and 5 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
CPlain *g_pKept;
CPlain g_Shared;
DMibReturnsThreadLocal CPlain &fg_Counter();

// 2: DMibReturnsPart on top of the walk from before this work: what the body
// gives back of another argument is still told.
CPlain *fg_PickPart(DMibReturnsPart() CPlain *_pA, CPlain *_pB) { return _pB; }
CPlain *fg_PickTwin(CPlain *_pA, CPlain *_pB) { return _pB; }
void fg_Pick()
{
	g_pKept = fg_PickPart(&g_Shared, &fg_Counter()); // W (not reported by 6d2991ef8181)
	g_pKept = fg_PickTwin(&g_Shared, &fg_Counter()); // W
	g_pKept = fg_PickPart(&fg_Counter(), &g_Shared); // W by the part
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
}
