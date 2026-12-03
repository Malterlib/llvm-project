// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: old}}" -- -I %S/Inputs

// Assignment 31 (CONTRACTS.md §2.8, list D on the new core): the edges and the tests of the premises the rule relies on
// (REDESIGN-STATE.md "Assignment 31", item 1), by both engines. Where they differ: fg_PR3_ConstReferenceParameter (new
// only: a local given to a reference parameter, to const too, is taken), fg_PR6_AddressOf (old only:
// `__builtin_addressof` is lowered as `&`).
// Assignment 31 item 1, part 2: edges and the premises' tests (`// T:W` the text says reported, `// T:C` clean).
#include "malterlib-actor-phase.h"
#include <tuple>
void *operator new(__SIZE_TYPE__, void *_p) noexcept;
int g_Int;
struct CPlain { int m_Value; CPlain *m_pNext; };
CPlain g_Shared;
thread_local CPlain t_X;
thread_local CPlain t_Y;
thread_local CPlain *t_pX = nullptr;
DMibReturnsThreadLocal CPlain &fg_Hidden();
DMibReturnsThreadLocal CPlain *fg_HiddenPointer();
CPlain *fg_PlainPointer();
CPlain *fg_LoadPart(DMibReturnsPart() CPlain *const &_pSlot);
CPlain *fg_LoadPartByValue(DMibReturnsPart() CPlain *_p);
void fg_TakeConst(CPlain *const &_pSlot);
void fg_TakeConstPointer(CPlain *const *_ppSlot);
struct CHolder { CPlain *m_p; };

// PR3: a local whose address is never taken holds only what its stores put there
DMibReturnsThreadLocal CPlain *fg_PR3_ConstReferenceParameter()
{
	CPlain *pLocal = &t_X;
	fg_TakeConst(pLocal);
	return pLocal; // T:C E bound to a reference to const: can't be changed through it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_ConstReferenceParameter' is declared to return thread-local data of the thread that calls it{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_PointerToConstSlot()
{
	CPlain *pLocal = &t_X;
	fg_TakeConstPointer(&pLocal);
	return pLocal; // T:C E a pointer to a const slot
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_PointerToConstSlot' is declared to return thread-local data of the thread that calls it (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_PointerToConstSlot' is declared to return thread-local data of the thread that calls it (DMi{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_CapturedByReference()
{
	CPlain *pLocal = &t_X;
	auto fSet = [&] { pLocal = &g_Shared; };
	(void)fSet;
	return pLocal; // T:W captured by reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_CapturedByReference' is declared to return thread-local data of the thread that calls it (DM{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_CapturedByReference' is declared to return thread-local data of the thread that calls it (DM{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_CapturedByReferenceCalled()
{
	CPlain *pLocal = &t_X;
	[&] { pLocal = &g_Shared; }();
	return pLocal; // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_CapturedByReferenceCalled' is declared to return thread-local data of the thread that calls {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_CapturedByReferenceCalled' is declared to return thread-local data of the thread that calls {{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_Memcpy()
{
	CPlain *pLocal = &t_X;
	CPlain *pOther = &g_Shared;
	__builtin_memcpy(&pLocal, &pOther, sizeof(pLocal));
	return pLocal; // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_Memcpy' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_Memcpy' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_Union()
{
	union { CPlain *m_p; __UINTPTR_TYPE__ m_i; } Pun;
	Pun.m_p = &t_X;
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and b{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:12: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and b{{.*}}
	Pun.m_i = (__UINTPTR_TYPE__)&g_Shared;
	return Pun.m_p; // T:W a union member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_Union' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_Union' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_ReferenceAlias()
{
	CPlain *pLocal = &t_X;
	CPlain *&rAlias = pLocal;
	rAlias = &g_Shared;
	return pLocal; // T:W written through a reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_ReferenceAlias' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_ReferenceAlias' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_StructMember()
{
	CHolder Holder{&t_X};
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:17: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and b{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:17: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and b{{.*}}
	return Holder.m_p; // T:C E a member of a local struct
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_StructMember' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_StructMember' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_Loop(int _n)
{
	CPlain *pLocal = &t_X;
	for (int i = 0; i < _n; ++i)
		pLocal = i ? &t_Y : nullptr;
	return pLocal; // T:C
}
DMibReturnsThreadLocal CPlain *fg_PR3_Tie()
{
	CPlain *pLocal = &t_X;
	std::tie(pLocal) = std::make_tuple(&g_Shared);
	return pLocal; // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_Tie' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_Tie' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_ThreadLocalLocal()
{
	thread_local CPlain *l_p = &t_X;
	return l_p; // T:W a thread_local pointer's value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_ThreadLocalLocal' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_ThreadLocalLocal' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_StaticLocalPointer()
{
	static CPlain *s_p = &t_X;
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: a pointer to thread-local data is stored in the static 's_p', which can outlive the expression and b{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: a pointer to thread-local data is stored in the static 's_p', which can outlive the expression and b{{.*}}
	return s_p; // T:W a static's value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_StaticLocalPointer' is declared to return thread-local data of the thread that calls it (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_StaticLocalPointer' is declared to return thread-local data of the thread that calls it (DMi{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_PlacementNew()
{
	CPlain *pLocal = &t_X;
	new (&pLocal) CPlain *(&g_Shared);
	return pLocal; // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR3_PlacementNew' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR3_PlacementNew' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR3_ConstLocal()
{
	CPlain *const pLocal = &t_X;
	fg_TakeConst(pLocal);
	return pLocal; // T:C
}
DMibReturnsThreadLocal CPlain *fg_PR3_ValuePartOfLocalGivenByValue()
{
	CPlain *pLocal = &t_X;
	return fg_LoadPartByValue(pLocal); // T:C E the parameter form by value (PLACE class of a pointer)
}

// PR4: a call of an annotated function gives what it is declared to
DMibReturnsThreadLocal CPlain *fg_PR4_PointerToUnannotated()
{
	CPlain *(*pFunction)() = &fg_PlainPointer;
	return pFunction(); // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR4_PointerToUnannotated' is declared to return thread-local data of the thread that calls it (D{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR4_PointerToUnannotated' is declared to return thread-local data of the thread that calls it (D{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_PR4_PointerAssigned(bool _b)
{
	CPlain *(*pFunction)() = &fg_HiddenPointer;
	if (_b)
		pFunction = &fg_PlainPointer;
	return pFunction(); // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_PR4_PointerAssigned' is declared to return thread-local data of the thread that calls it (DMibRe{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_PR4_PointerAssigned' is declared to return thread-local data of the thread that calls it (DMibRe{{.*}}
}
struct CBase { DMibReturnsThreadLocal virtual CPlain *f_Get(); };
struct CBad : CBase { CPlain *f_Get() override; };
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:31: warning: 'f_Get' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLo{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:31: warning: 'f_Get' isn't declared to return thread-local data (DMibReturnsThreadLocal, DMibReturnsGivenThreadLo{{.*}}
DMibReturnsThreadLocal CPlain *fg_PR4_Virtual(CBase &_Base) { return _Base.f_Get(); } // T:C the override is reported where it is declared
struct CBuilding
{
	DMibReturnsThreadLocal CPlain *f_Get();
	CPlain *m_p;
	CBuilding() : m_p(f_Get()) {}
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:20: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and b{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:20: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and b{{.*}}
};
CPlain *fg_LateAnnotated();
DMibReturnsThreadLocal CPlain *fg_LateAnnotated();
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:32: warning: 'fg_LateAnnotated' is declared DMibReturnsThreadLocal here, but not where it is first declared, so t{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:32: warning: 'fg_LateAnnotated' is declared DMibReturnsThreadLocal here, but not where it is first declared, so t{{.*}}
DMibReturnsThreadLocal CPlain *fg_PR4_LaterDeclaration() { return fg_LateAnnotated(); } // T:W annotated only on a later declaration (misuse)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'fg_PR4_LaterDeclaration' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:67: warning: 'fg_PR4_LaterDeclaration' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}

// PR6: an explicit pointer cast designates the same storage
DMibReturnsThreadLocal CPlain *fg_PR6_AddressOf() { return __builtin_addressof(t_X); } // T:C E
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:60: warning: 'fg_PR6_AddressOf' is declared to return thread-local data of the thread that calls it (DMibReturnsT{{.*}}
DMibReturnsThreadLocal CPlain *fg_PR6_Forward() { return &NMib::fg_Forward<CPlain &>(t_X); } // T:C E
DMibReturnsThreadLocal CPlain *fg_PR6_DerefAddress() { return &*&t_X; } // T:C
DMibReturnsThreadLocal CPlain *fg_PR6_FunctionalCast() { using TP = CPlain *; return TP(&t_X); } // T:C E
DMibReturnsThreadLocal CPlain *fg_PR6_DoubleCast() { return (CPlain *)(char *)&t_X.m_Value; } // T:C E

// PR10: a structured binding of a thread_local decomposition names a part of it
struct CTupleLike { int m_A; };
template <int t_i> int &get(CTupleLike &) { return g_Int; }
namespace std
{
	template <> struct tuple_size<CTupleLike> { static constexpr int value = 1; };
	template <> struct tuple_element<0, CTupleLike> { using type = int; };
}
thread_local CTupleLike t_TupleLike;
DMibReturnsThreadLocal int *fg_PR10_TupleLike() { auto &[A] = t_TupleLike; return &A; } // T:W E get<> gives what it likes
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:83: warning: 'fg_PR10_TupleLike' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:83: warning: 'fg_PR10_TupleLike' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
struct CArrayPair { int m_Array[2]; };
thread_local int t_Pair2[2];
DMibReturnsThreadLocal int *fg_PR10_Array() { auto &[A, B] = t_Pair2; return &B; } // T:C

// PR11: a brace of one value is that value
DMibReturnsThreadLocal CPlain &fg_PR11_BraceReference() { return {t_X}; } // T:C E
DMibReturnsThreadLocal CPlain *fg_PR11_NestedBraces() { CPlain *pLocal{{&t_X}}; return pLocal; } // T:C E

// Reference results
DMibReturnsThreadLocal CPlain &fg_R_LocalReferenceConditional(bool _b)
{
	CPlain &rLocal = _b ? t_X : g_Shared;
	return rLocal; // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_R_LocalReferenceConditional' is declared to return thread-local data of the thread that calls it{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_R_LocalReferenceConditional' is declared to return thread-local data of the thread that calls it{{.*}}
}
DMibReturnsThreadLocal CPlain *&fg_R_SlotReference() { return t_pX; } // T:C E a reference to a thread_local pointer slot
DMibReturnsThreadLocal CPlain *const &fg_R_ConstSlotReference() { return t_pX; } // T:C E
DMibReturnsThreadLocal int &fg_R_Deref() { return *&t_X.m_Value; } // T:C
