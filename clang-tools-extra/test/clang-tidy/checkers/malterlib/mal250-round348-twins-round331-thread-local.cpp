// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_Listed;fg_ListedHinted'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData', malterlib-thread-local-storage.ThreadLocalFunctions: 'fg_Listed;fg_ListedHinted'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain

// Round 348: the twins of mal250-round331-thread-local.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
// Round 331, thread-local findings 1-5 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
// Of C++23: C++26 makes a return bound to a temporary ill-formed.
#pragma clang diagnostic ignored "-Wreturn-stack-address"
struct CData { int m_Value; };
struct CPlain { int m_Value; CPlain *m_pNext; };
struct CHolder { CPlain *m_p; };
CPlain g_Shared;
inline thread_local CPlain t_X;
inline thread_local CHolder t_Holder;
DMibReturnsThreadLocal CPlain &fg_Counter();

// 1: a materialized temporary is never thread-local data as a place.
CPlain *const &fg_Slot(DMibReturnsPart() CPlain *const &_p) { return _p; }
DMibReturnsThreadLocal CPlain *const &fg_SlotCall() { return fg_Slot(&t_X); } // W (not reported by 71f421aa469d)
DMibReturnsThreadLocal CPlain *const &fg_SlotLocal() { CPlain *const &r = &t_X; return r; } // W (not reported by 71f421aa469d)
DMibReturnsThreadLocal CPlain *const &fg_SlotDirect() { return &t_X; } // W (not reported by 71f421aa469d)

// 2: a result the depth limit cut off is not memoized, in either order; a
// local's values are decided from depth 0 wherever the local is first met.
DMibReturnsThreadLocal CPlain *fg_DeepFirst30(bool bA)
{
	CPlain *p = &t_X;
	CPlain *q = p;
	if (bA)
		return bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (q)))))))))))))))))))))))))))))); // C (reported by 71f421aa469d)
	return q; // C (reported by 71f421aa469d)
}
DMibReturnsThreadLocal CPlain *fg_DeepLast30(bool bA)
{
	CPlain *p = &t_X;
	CPlain *q = p;
	if (bA)
		return q; // C
	return bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (q)))))))))))))))))))))))))))))); // C
}
DMibReturnsThreadLocal CPlain *fg_DeepFirst40(bool bA)
{
	CPlain *p = &t_X;
	CPlain *q = p;
	if (bA)
		return bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (q)))))))))))))))))))))))))))))))))))))))); // W cut off
	return q; // C
}
DMibReturnsThreadLocal CPlain *fg_DeepLast40(bool bA)
{
	CPlain *p = &t_X;
	CPlain *q = p;
	if (bA)
		return q; // C
	return bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (bA ? nullptr : (q)))))))))))))))))))))))))))))))))))))))); // W cut off
}

// 3: a reference to plain data bound to another such reference is followed.
DMibReturnsThreadLocal CPlain &fg_References()
{
	CPlain &a = fg_Counter();
	CPlain &b = a;
	return b; // C (reported by 71f421aa469d)
}

// 4: judged as the same expression written on the argument itself.
CHolder *fg_PartOf( CHolder *_pHolder);
CPlain *g_pStored;
void fg_StoreThroughPart()
{
	fg_PartOf(&t_Holder)->m_p = &t_X; // C as the direct form
	t_Holder.m_p = &t_X; // C
}
void fg_SetPart(CPlain *_p) { CHolder Local; fg_PartOf(&Local)->m_p = _p; }
void fg_SetDirect(CPlain *_p) { CHolder Local; Local.m_p = _p; }
void fg_Stores()
{
	fg_SetPart(&t_X); // C as the direct form
	fg_SetDirect(&t_X); // C
}

// 5: a listed function by the listed rule first, whatever annotations it carries.
CData &fg_ListedHinted(int _ThreadID,  CPlain &_Hint = g_Shared);
DMibReturnsGivenThreadLocal inline CData &fg_GivenHinted(int _ThreadID) { return fg_ListedHinted(_ThreadID); } // C (reported by 71f421aa469d)
