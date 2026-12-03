// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.Engine: old}}" -- -I %S/Inputs

// Assignment 31 (CONTRACTS.md §2.8, list D on the new core): each proof form and each thing that must not be proven, by
// both engines (REDESIGN-STATE.md "Assignment 31", item 1). `// T:W` = §2.8's text says reported, `// T:C` = clean.
// Where they differ: fg_P7_LocalLaterStore
// (new only: a local is proven by all its stores), fg_P9_ReferenceCast (old only: a reference cast is lowered as the
// pointer cast it is).


#include "malterlib-actor-phase.h"
int g_Int;
struct CPlain { int m_Value; int &m_rValue = g_Int; CPlain *m_pNext; int m_Array[4]; mutable int m_Mutable; };
struct CDerived : CPlain {};
struct CPair { int m_A; int m_B; };
union UBoth { int m_Int; float m_Float; };
CPlain g_Shared;
CPair g_Pair;
thread_local CPlain t_X;
thread_local CPlain const t_cX{0};
thread_local CDerived t_D;
thread_local CPlain t_Array[4];
thread_local CPlain *t_pX = nullptr;
thread_local CPlain &t_rX = g_Shared;
thread_local CPair t_Pair;
thread_local UBoth t_Union;
thread_local int t_Int;
__thread int t_GnuInt;
struct CStatic { static thread_local CPlain ms_X; CPlain m_Own; };
DMibReturnsThreadLocal CPlain &fg_Hidden();
DMibReturnsThreadLocal CPlain *fg_HiddenPointer();
DMibReturnsGivenThreadLocal CPlain &fg_GivenHidden(int _Thread);
CPlain &fg_Plain();
CPlain *fg_PartOf(DMibReturnsPart() CPlain *_p);
CPlain &fg_PartRef(DMibReturnsPart() CPlain &_r);
CPlain *fg_LoadPart(DMibReturnsPart() CPlain *const &_pSlot);
void fg_Nop();
template <typename t_CData> struct TCThreadLocal
{
	t_CData *f_Get();
	t_CData *f_GetForThread(int _Thread);
	t_CData *operator->();
};
TCThreadLocal<CPlain> g_TL;
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:23: warning: 'g_TL' holds 'CPlain' for each thread, which isn't one of ThreadLocalTypes, so it isn't taken as thr{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:23: warning: 'g_TL' holds 'CPlain' for each thread, which isn't one of ThreadLocalTypes, so it isn't taken as thr{{.*}}
namespace NMib::NConcurrency
{
	struct CConcurrencyThreadLocal { CPlain m_Data; };
	CConcurrencyThreadLocal &fg_ConcurrencyThreadLocal();
}

// P1 a thread_local variable
DMibReturnsThreadLocal CPlain *fg_P1_Address() { return &t_X; } // T:C
DMibReturnsThreadLocal CPlain &fg_P1_Reference() { return t_X; } // T:C
DMibReturnsThreadLocal CPlain const *fg_P1_Const() { return &t_cX; } // T:C
DMibReturnsThreadLocal int *fg_P1_Int() { return &t_Int; } // T:C
DMibReturnsThreadLocal int *fg_P1_GnuThread() { return &t_GnuInt; } // T:C E __thread
DMibReturnsThreadLocal CPlain *fg_P1_StaticMember() { return &CStatic::ms_X; } // T:C E a static thread_local member
DMibReturnsThreadLocal CPlain *fg_P1_StaticMemberAccess(CStatic &_s) { return &_s.ms_X; } // T:C E named by member access
DMibReturnsThreadLocal CPlain *fg_P1_ReferenceVariable() { return &t_rX; } // T:W E a thread_local reference refers elsewhere
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'fg_P1_ReferenceVariable' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:67: warning: 'fg_P1_ReferenceVariable' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
DMibReturnsThreadLocal CPlain *fg_P1_LocalStaticThreadLocal() { static thread_local CPlain s_X; return &s_X; } // T:C E
DMibReturnsThreadLocal CPlain *fg_P1_LocalThreadLocal() { thread_local CPlain l_X; return &l_X; } // T:C E

// P2 a part by containment: a member
DMibReturnsThreadLocal int *fg_P2_Member() { return &t_X.m_Value; } // T:C
DMibReturnsThreadLocal int &fg_P2_MemberRef() { return t_X.m_Value; } // T:C
DMibReturnsThreadLocal int *fg_P2_ReferenceMember() { return &t_X.m_rValue; } // T:W a reference member refers elsewhere
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:62: warning: 'fg_P2_ReferenceMember' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:62: warning: 'fg_P2_ReferenceMember' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
DMibReturnsThreadLocal int *fg_P2_MutableMember() { return &t_X.m_Mutable; } // T:C E mutable
DMibReturnsThreadLocal int *fg_P2_UnionMember() { return &t_Union.m_Int; } // T:C E a union member
DMibReturnsThreadLocal int *fg_P2_MemberArray() { return &t_X.m_Array[2]; } // T:C an element of a member array
DMibReturnsThreadLocal int *fg_P2_MemberArrayDecay() { return t_X.m_Array; } // T:C E decay
DMibReturnsThreadLocal CPlain *fg_P2_PointerMember() { return t_X.m_pNext; } // T:W a pointer member's value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'fg_P2_PointerMember' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'fg_P2_PointerMember' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
DMibReturnsThreadLocal int *fg_P2_ThroughPointerMember() { return &t_X.m_pNext->m_Value; } // T:W through a pointer member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'fg_P2_ThroughPointerMember' is declared to return thread-local data of the thread that calls it (DM{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:67: warning: 'fg_P2_ThroughPointerMember' is declared to return thread-local data of the thread that calls it (DM{{.*}}

// P3 a part by containment: an element
DMibReturnsThreadLocal CPlain *fg_P3_Element() { return &t_Array[1]; } // T:C
DMibReturnsThreadLocal CPlain *fg_P3_ElementVariable(int _i) { return &t_Array[_i]; } // T:C E index not constant
DMibReturnsThreadLocal CPlain *fg_P3_Decay() { return t_Array; } // T:C E
DMibReturnsThreadLocal CPlain *fg_P3_PointerArithmetic() { return t_Array + 1; } // T:C E pointer arithmetic
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'fg_P3_PointerArithmetic' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:67: warning: 'fg_P3_PointerArithmetic' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
DMibReturnsThreadLocal CPlain *fg_P3_IndexReversed() { return &1[t_Array]; } // T:C E
DMibReturnsThreadLocal CPlain *fg_P3_ThroughPointer() { return &t_pX[1]; } // T:W an element through a pointer it holds
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_P3_ThroughPointer' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_P3_ThroughPointer' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}

// P4 a part by containment: a base
DMibReturnsThreadLocal CPlain *fg_P4_Base() { return &t_D; } // T:C
DMibReturnsThreadLocal CPlain *fg_P4_BaseCast() { return static_cast<CPlain *>(&t_D); } // T:C
DMibReturnsThreadLocal CPlain &fg_P4_BaseReference() { return t_D; } // T:C
DMibReturnsThreadLocal CDerived *fg_P4_ToDerived() { return static_cast<CDerived *>(&t_X); } // T:C E to a derived class

// P5 the result of a call annotated or listed the same way
DMibReturnsThreadLocal CPlain &fg_P5_Annotated() { return fg_Hidden(); } // T:C
DMibReturnsThreadLocal CPlain *fg_P5_AnnotatedAddress() { return &fg_Hidden(); } // T:C
DMibReturnsThreadLocal CPlain *fg_P5_AnnotatedPointer() { return fg_HiddenPointer(); } // T:C
DMibReturnsThreadLocal int *fg_P5_PartOfAnnotated() { return &fg_Hidden().m_Value; } // T:C
DMibReturnsThreadLocal CPlain *fg_P5_Unannotated() { return &fg_Plain(); } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'fg_P5_Unannotated' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:61: warning: 'fg_P5_Unannotated' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
DMibReturnsThreadLocal CPlain *fg_P5_ListedObject() { return &NMib::NConcurrency::fg_ConcurrencyThreadLocal().m_Data; } // T:C listed
DMibReturnsThreadLocal CPlain *fg_P5_ListedGet() { return g_TL.f_Get(); } // T:C listed
DMibReturnsThreadLocal CPlain *fg_P5_ListedArrow() { return g_TL.operator->(); } // T:C listed
DMibReturnsThreadLocal CPlain *fg_P5_ListedExplicit() { return g_TL.f_GetForThread(1); } // T:W the explicit-thread form in the calling form
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_P5_ListedExplicit' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_P5_ListedExplicit' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_P5_GivenListedExplicit(int _Thread) { return g_TL.f_GetForThread(_Thread); } // T:C
DMibReturnsGivenThreadLocal CPlain *fg_P5_GivenAnnotated(int _Thread) { return &fg_GivenHidden(_Thread); } // T:C
DMibReturnsGivenThreadLocal CPlain *fg_P5_GivenListedGet(int) { return g_TL.f_Get(); } // T:W the calling thread's
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:72: warning: 'fg_P5_GivenListedGet' is declared to return thread-local data of the thread its arguments name (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:72: warning: 'fg_P5_GivenListedGet' is declared to return thread-local data of the thread its arguments name (DMi{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_P5_GivenCalling(int) { return &fg_Hidden(); } // T:W the calling thread's
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'fg_P5_GivenCalling' is declared to return thread-local data of the thread its arguments name (DMibR{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:70: warning: 'fg_P5_GivenCalling' is declared to return thread-local data of the thread its arguments name (DMibR{{.*}}
DMibReturnsGivenThreadLocal CPlain *fg_P5_GivenThreadLocal(int) { return &t_X; } // T:W the calling thread's
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:74: warning: 'fg_P5_GivenThreadLocal' is declared to return thread-local data of the thread its arguments name (D{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'fg_P5_GivenThreadLocal' is declared to return thread-local data of the thread its arguments name (D{{.*}}
DMibReturnsThreadLocal CPlain *fg_P5_CallingGiven() { return &fg_GivenHidden(1); } // T:W another thread's
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:62: warning: 'fg_P5_CallingGiven' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:62: warning: 'fg_P5_CallingGiven' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
DMibReturnsThreadLocal CPlain *fg_P5_ThroughLocalPointer()
{
	CPlain *(*pFunction)() = &fg_HiddenPointer;
	return pFunction(); // T:C E a call through a local function pointer
}
DMibReturnsThreadLocal CPlain *fg_P5_Lambda() { return [] { return &t_X; }(); } // T:W E a lambda's result is not a declared one
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'fg_P5_Lambda' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:68: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:56: warning: 'fg_P5_Lambda' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:68: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}

// P6 a DMibReturnsPart call
DMibReturnsThreadLocal CPlain *fg_P6_PlaceProven() { return fg_PartOf(&t_X); } // T:C
DMibReturnsThreadLocal CPlain *fg_P6_PlaceUnproven() { return fg_PartOf(&g_Shared); } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'fg_P6_PlaceUnproven' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'fg_P6_PlaceUnproven' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
DMibReturnsThreadLocal CPlain *fg_P6_PlaceRef() { return &fg_PartRef(t_X); } // T:C
DMibReturnsThreadLocal CPlain *fg_P6_ValueOfThreadLocalSlot() { return fg_LoadPart(t_pX); } // T:W the value a thread_local holds
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:72: warning: 'fg_P6_ValueOfThreadLocalSlot' is declared to return thread-local data of the thread that calls it ({{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:72: warning: 'fg_P6_ValueOfThreadLocalSlot' is declared to return thread-local data of the thread that calls it ({{.*}}
DMibReturnsThreadLocal CPlain *fg_P6_ValueOfLocal()
{
	CPlain *pLocal = &t_X;
	return fg_LoadPart(pLocal); // T:C E the value of a local proven by its stores
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_P6_ValueOfLocal' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_P6_ValueOfLocal' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_P6_ValueOfPrvalue() { return fg_LoadPart(&t_X); } // T:C E a prvalue
DMibReturnsGivenThreadLocal CPlain *fg_P6_GivenPart(int _Thread) { return fg_PartOf(&fg_GivenHidden(_Thread)); } // T:C
DMibReturnsGivenThreadLocal CPlain *fg_P6_GivenPartOfCalling(int) { return fg_PartOf(&t_X); } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:76: warning: 'fg_P6_GivenPartOfCalling' is declared to return thread-local data of the thread its arguments name {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:76: warning: 'fg_P6_GivenPartOfCalling' is declared to return thread-local data of the thread its arguments name {{.*}}

// P7 locals
DMibReturnsThreadLocal CPlain *fg_P7_Local() { CPlain *pLocal = &t_X; return pLocal; } // T:C
DMibReturnsThreadLocal CPlain *fg_P7_LocalNull(bool _b)
{
	CPlain *pLocal = &t_X;
	if (_b)
		pLocal = nullptr;
	return pLocal; // T:C
}
DMibReturnsThreadLocal CPlain *fg_P7_LocalUnproven(bool _b)
{
	CPlain *pLocal = &t_X;
	if (_b)
		pLocal = &g_Shared;
	return pLocal; // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_P7_LocalUnproven' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_P7_LocalUnproven' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_P7_LocalLaterStore(bool _b)
{
	CPlain *pLocal = &t_X;
	if (_b)
		return pLocal; // T:C E only a later store is unproven (all stores: reported)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:10: warning: 'fg_P7_LocalLaterStore' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
	pLocal = &g_Shared;
	return nullptr;
}
void fg_Take(CPlain **_ppSlot);
DMibReturnsThreadLocal CPlain *fg_P7_AddressTaken()
{
	CPlain *pLocal = &t_X;
	fg_Take(&pLocal);
	return pLocal; // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_P7_AddressTaken' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_P7_AddressTaken' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_P7_LocalReference() { CPlain &rLocal = t_X; return &rLocal; } // T:C
DMibReturnsThreadLocal CPlain &fg_P7_LocalReferenceReturned() { CPlain &rLocal = t_X; return rLocal; } // T:C
DMibReturnsThreadLocal CPlain *fg_P7_LocalNoInitializer(bool _b)
{
	CPlain *pLocal;
	if (_b)
		pLocal = &t_X;
	else
		pLocal = nullptr;
	return pLocal; // T:C E
}
DMibReturnsThreadLocal CPlain *fg_P7_Chain() { CPlain *pA = &t_X; CPlain *pB = pA; return pB; } // T:C E

// P8 conditionals, comma, parentheses, conversions
DMibReturnsThreadLocal CPlain *fg_P8_Conditional(bool _b) { return _b ? &t_X : nullptr; } // T:C
DMibReturnsThreadLocal CPlain *fg_P8_ConditionalUnproven(bool _b) { return _b ? &t_X : &g_Shared; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:76: warning: 'fg_P8_ConditionalUnproven' is declared to return thread-local data of the thread that calls it (DMi{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:76: warning: 'fg_P8_ConditionalUnproven' is declared to return thread-local data of the thread that calls it (DMi{{.*}}
DMibReturnsThreadLocal CPlain &fg_P8_ConditionalGlvalue(bool _b) { return _b ? t_X : t_Array[0]; } // T:C
DMibReturnsThreadLocal CPlain *fg_P8_Comma() { return (fg_Nop(), &t_X); } // T:C
DMibReturnsThreadLocal CPlain *fg_P8_Parentheses() { return ((&t_X)); } // T:C
DMibReturnsThreadLocal void *fg_P8_ToVoid() { return &t_X; } // T:C
DMibReturnsThreadLocal void const *fg_P8_ToConstVoid() { return &t_X; } // T:C
DMibReturnsThreadLocal CPlain const *fg_P8_ConstAdded() { return const_cast<CPlain const *>(&t_X); } // T:C
DMibReturnsThreadLocal bool fg_P8_Bool() { return &t_X; } // T:W E a truth value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: 'fg_P8_Bool' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: 'fg_P8_Bool' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
DMibReturnsThreadLocal CPlain *fg_P8_Move() { CPlain *pLocal = &t_X; return NMib::fg_Move(pLocal); } // T:C

// P9 an explicit cast to another pointer type
DMibReturnsThreadLocal char *fg_P9_Reinterpret() { return reinterpret_cast<char *>(&t_X); } // T:C
DMibReturnsThreadLocal CPlain *fg_P9_FromVoid() { return static_cast<CPlain *>(static_cast<void *>(&t_X)); } // T:C
DMibReturnsThreadLocal CPlain *fg_P9_CStyle() { return (CPlain *)(void *)&t_X; } // T:C
DMibReturnsThreadLocal CPlain *fg_P9_ConstRemoved() { return const_cast<CPlain *>(&t_cX); } // T:C E a cast that removes const
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:62: warning: 'fg_P9_ConstRemoved' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:62: warning: 'fg_P9_ConstRemoved' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
DMibReturnsThreadLocal CPlain *fg_P9_CStyleConstRemoved() { return (CPlain *)&t_cX; } // T:C E
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:68: warning: 'fg_P9_CStyleConstRemoved' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:68: warning: 'fg_P9_CStyleConstRemoved' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
DMibReturnsThreadLocal CPlain *fg_P9_ThroughInteger() { return (CPlain *)(__UINTPTR_TYPE__)&t_X; } // T:W E through an integer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_P9_ThroughInteger' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_P9_ThroughInteger' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
DMibReturnsThreadLocal CPlain &fg_P9_ReferenceCast() { return reinterpret_cast<CPlain &>(t_Int); } // T:C E a reference cast
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:63: warning: 'fg_P9_ReferenceCast' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}

// P10 null in each spelling
DMibReturnsThreadLocal CPlain *fg_P10_Nullptr() { return nullptr; } // T:C
DMibReturnsThreadLocal CPlain *fg_P10_Zero() { return 0; } // T:C
DMibReturnsThreadLocal CPlain *fg_P10_Null() { return __null; } // T:C
DMibReturnsThreadLocal CPlain *fg_P10_Braces() { return {}; } // T:C
DMibReturnsThreadLocal CPlain *fg_P10_ValueInit() { using TP = CPlain *; return TP(); } // T:C
DMibReturnsThreadLocal CPlain *fg_P10_CastNull() { return (CPlain *)0; } // T:C E
DMibReturnsThreadLocal CPlain *fg_P10_ConstantLocal() { constexpr CPlain *pNull = nullptr; return pNull; } // T:C E
DMibReturnsThreadLocal CPlain *fg_P10_ConditionalNull(bool _b) { return _b ? nullptr : 0; } // T:C

// P11 a structured binding of a thread_local decomposition
thread_local auto [t_A, t_B] = CPair{};
DMibReturnsThreadLocal int *fg_P11_Binding() { return &t_A; } // T:C
DMibReturnsThreadLocal int *fg_P11_ReferenceDecomposition() { auto &[A, B] = t_Pair; return &A; } // T:C
DMibReturnsThreadLocal int *fg_P11_SharedDecomposition() { auto &[A, B] = g_Pair; return &A; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:90: warning: 'fg_P11_SharedDecomposition' is declared to return thread-local data of the thread that calls it (DM{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:90: warning: 'fg_P11_SharedDecomposition' is declared to return thread-local data of the thread that calls it (DM{{.*}}
DMibReturnsThreadLocal int *fg_P11_CopyDecomposition() { auto [A, B] = t_Pair; return &A; } // T:W a copy is a local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:87: warning: 'fg_P11_CopyDecomposition' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:87: warning: 'fg_P11_CopyDecomposition' is declared to return thread-local data of the thread that calls it (DMib{{.*}}

// P12 a brace of one value
DMibReturnsThreadLocal CPlain *fg_P12_Brace() { return {&t_X}; } // T:C
DMibReturnsThreadLocal CPlain *fg_P12_BraceUnproven() { return {&g_Shared}; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'fg_P12_BraceUnproven' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'fg_P12_BraceUnproven' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
DMibReturnsThreadLocal CPlain *fg_P12_LocalBrace() { CPlain *pLocal{&t_X}; return pLocal; } // T:C

// N1 static
DMibReturnsThreadLocal CPlain *fg_N1_Static() { static CPlain s_X; return &s_X; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:75: warning: 'fg_N1_Static' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:75: warning: 'fg_N1_Static' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
DMibReturnsThreadLocal CPlain *fg_N1_StaticMember() { static CPlain s_X; return &s_X; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:81: warning: 'fg_N1_StaticMember' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:81: warning: 'fg_N1_StaticMember' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// N2 global
DMibReturnsThreadLocal CPlain *fg_N2_Global() { return &g_Shared; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'fg_N2_Global' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'fg_N2_Global' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
DMibReturnsThreadLocal int *fg_N2_GlobalMember() { return &g_Shared.m_Value; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'fg_N2_GlobalMember' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:59: warning: 'fg_N2_GlobalMember' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// N3 a local's address
DMibReturnsThreadLocal CPlain *fg_N3_LocalAddress() { CPlain Local{t_X}; return &Local; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:81: warning: 'fg_N3_LocalAddress' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:81: warning: 'fg_N3_LocalAddress' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// N4 a heap pointer
DMibReturnsThreadLocal CPlain *fg_N4_Heap() { return new CPlain{t_X}; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'fg_N4_Heap' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'fg_N4_Heap' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
// N5 a parameter
DMibReturnsThreadLocal CPlain *fg_N5_Parameter(CPlain *_p) { return _p; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:69: warning: 'fg_N5_Parameter' is declared to return thread-local data of the thread that calls it (DMibReturnsTh{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:69: warning: 'fg_N5_Parameter' is declared to return thread-local data of the thread that calls it (DMibReturnsTh{{.*}}
DMibReturnsThreadLocal CPlain &fg_N5_ReferenceParameter(CPlain &_r) { return _r; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:78: warning: 'fg_N5_ReferenceParameter' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:78: warning: 'fg_N5_ReferenceParameter' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
DMibReturnsThreadLocal CPlain *fg_N5_ParameterAssigned(CPlain *_p) { _p = &t_X; return _p; } // T:W E a parameter given a proven value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:88: warning: 'fg_N5_ParameterAssigned' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:88: warning: 'fg_N5_ParameterAssigned' is declared to return thread-local data of the thread that calls it (DMibR{{.*}}
// N6 a member of this
struct CHolder
{
	CPlain m_Own;
	CPlain *m_pOwn;
	DMibReturnsThreadLocal CPlain *f_N6_Member() { return &m_Own; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'f_N6_Member' is declared to return thread-local data of the thread that calls it (DMibReturnsThread{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'f_N6_Member' is declared to return thread-local data of the thread that calls it (DMibReturnsThread{{.*}}
	DMibReturnsThreadLocal CPlain *f_N6_PointerMember() { return m_pOwn; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'f_N6_PointerMember' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:63: warning: 'f_N6_PointerMember' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
	DMibReturnsThreadLocal CPlain *f_N6_This() { return reinterpret_cast<CPlain *>(this); } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:54: warning: 'f_N6_This' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLo{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:54: warning: 'f_N6_This' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadLo{{.*}}
	DMibReturnsThreadLocal static CPlain *fs_N6_StaticMember() { return &t_X; } // T:C a static member function
	DMibReturnsThreadLocal CPlain *f_N6_ThreadLocalInMember() { return &t_X; } // T:C
};
// N8 a thread_local loaded through a pointer it holds; N9 a thread_local pointer's value
DMibReturnsThreadLocal CPlain *fg_N9_PointerValue() { return t_pX; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:62: warning: 'fg_N9_PointerValue' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:62: warning: 'fg_N9_PointerValue' is declared to return thread-local data of the thread that calls it (DMibReturn{{.*}}
DMibReturnsThreadLocal CPlain &fg_N8_Through() { return *t_pX; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_N8_Through' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_N8_Through' is declared to return thread-local data of the thread that calls it (DMibReturnsThre{{.*}}
DMibReturnsThreadLocal int *fg_N8_ThroughMember() { return &t_pX->m_Value; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:60: warning: 'fg_N8_ThroughMember' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:60: warning: 'fg_N8_ThroughMember' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
DMibReturnsThreadLocal CPlain *fg_N8_LocalCopyOfPointer() { CPlain *pLocal = t_pX; return pLocal; } // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:91: warning: 'fg_N8_LocalCopyOfPointer' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:91: warning: 'fg_N8_LocalCopyOfPointer' is declared to return thread-local data of the thread that calls it (DMib{{.*}}
// N10 a reference to a thread_local captured by a lambda called later
DMibReturnsThreadLocal CPlain *fg_N10_CapturedLater()
{
	auto fGet = [&rX = t_X]() -> CPlain * { return &rX; };
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:49: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:49: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
	return fGet(); // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_N10_CapturedLater' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_N10_CapturedLater' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
}
DMibReturnsThreadLocal CPlain *fg_N10_CapturedInPlace() { return [&rX = t_X]() -> CPlain * { return &rX; }(); } // T:W E called in place
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'fg_N10_CapturedInPlace' is declared to return thread-local data of the thread that calls it (DMibRe{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:101: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:66: warning: 'fg_N10_CapturedInPlace' is declared to return thread-local data of the thread that calls it (DMibRe{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:101: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
// N11 a coroutine
DMibReturnsThreadLocal TCFuture<CPlain *> fg_N11_Coroutine() { co_return &t_X; } // T:W misuse
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:43: warning: 'fg_N11_Coroutine' is a coroutine declared DMibReturnsThreadLocal, which on a coroutine is a misuse:{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:74: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:43: warning: 'fg_N11_Coroutine' is a coroutine declared DMibReturnsThreadLocal, which on a coroutine is a misuse:{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:74: warning: a pointer to thread-local data is returned as a type that isn't a pointer to a thread-local type, so{{.*}}
// N12 by value and classes
DMibReturnsThreadLocal CPlain fg_N12_ByValue() { return t_X; } // T:W E a copy
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'fg_N12_ByValue' is declared to return thread-local data of the thread that calls it (DMibReturnsThr{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'fg_N12_ByValue' is declared to return thread-local data of the thread that calls it (DMibReturnsThr{{.*}}
struct CView { CPlain *m_p; };
DMibReturnsThreadLocal CView fg_N12_View() { return CView{&t_X}; } // T:W E a class holding a proven pointer
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:53: warning: 'fg_N12_View' is declared to return thread-local data of the thread that calls it (DMibReturnsThread{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:53: warning: 'fg_N12_View' is declared to return thread-local data of the thread that calls it (DMibReturnsThread{{.*}}
DMibReturnsThreadLocal int fg_N12_Int() { return t_Int; } // T:W E a number
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'fg_N12_Int' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:50: warning: 'fg_N12_Int' is declared to return thread-local data of the thread that calls it (DMibReturnsThreadL{{.*}}
DMibReturnsThreadLocal CPlain *fg_N12_TwoReturns(bool _b)
{
	if (_b)
		return &t_X; // T:C
	return &g_Shared; // T:W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:9: warning: 'fg_N12_TwoReturns' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:9: warning: 'fg_N12_TwoReturns' is declared to return thread-local data of the thread that calls it (DMibReturns{{.*}}
}
