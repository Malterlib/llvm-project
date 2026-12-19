// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 65 item 1: the phase rows' one view relation. A view of a collection is any value from whose places its
// storage (the collection, or a data member of its class) is reached by loads at any pointer or reference depth, never
// past an entry (what a list call gives of an element); changeable by the constness along the type it is taken
// through. A `co_return` or `co_yield` of one is a return. A callee with a body in the unit gives what its body returns
// of its object and of what it is given (`std::ref(It).get()` is `It`). W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CE
{
	int m_V = 0;
};
using CEntryMap = TCMap<int, CE>;
template <typename t_CValue>
struct TCPool
{
	t_CValue *mp_pFirst = nullptr;
	int mp_Count = 0;
	void f_Clear();
};
template <typename t_CValue>
struct TCGenerator
{
	struct promise_type
	{
		TCGenerator get_return_object();
		std::suspend_always initial_suspend() noexcept;
		std::suspend_always final_suspend() noexcept;
		std::suspend_always yield_value(t_CValue const &_Value);
		void return_void();
		void unhandled_exception();
	};
};
namespace std
{
	template <class t_CType>
	struct reference_wrapper
	{
		t_CType *m_p;
		t_CType &get() const { return *m_p; }
	};
	template <class t_CType>
	reference_wrapper<t_CType> ref(t_CType &_Value) { return {&_Value}; }
	template <class t_CType>
	struct tuple1
	{
		t_CType m_V;
	};
	template <class t_CType>
	tuple1<t_CType &> tie(t_CType &_Value) { return {_Value}; }
	template <class t_CType>
	t_CType &get0(tuple1<t_CType &> const &_Tuple) { return _Tuple.m_V; }
}
namespace NOwned
{
	// An owner of OwnerTypes whose accesses have bodies: what it owns is its
	// pointer's referent, owned by the object that holds the owner.
	template <typename t_CType>
	struct TCUniquePointer
	{
		struct CData
		{
			t_CType *m_pPointTo = nullptr;
		};
		CData mp_Data;
		t_CType *operator -> () const { return mp_Data.m_pPointTo; }
		t_CType &operator * () const { return *mp_Data.m_pPointTo; }
	};
}
struct CState
{
	DMibActorEntries(Destroy) CMap m_Items;
};
void fg_ByConstRefToPointer(CMap *const &_pItems);
void fg_ByConstRefToConstPointer(CMap const *const &_pItems);
void fg_ByPointerToPointer(CMap **_ppItems);
void fg_ByRvaluePointer(CMap *&&_pItems);
template <typename t_CType>
void fg_GenericConstRef(t_CType const &_Value);
void fg_TakeInt(int &_Value);
void fg_TakeIntPointer(int *_pValue);
void fg_TakeEntry(CE &_Entry);
void fg_TakeEntryPointer(CE **_ppEntry);

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	DMibActorEntries(Destroy) CEntryMap mp_Entries;
	DMibActorEntries(Destroy) TCPool<CE> mp_Pool;
	CE **mp_ppFirst = nullptr;
	int *mp_pCount = nullptr;
	int *mp_pValue = nullptr;
	CE *mp_pEntry = nullptr;

	// Views at a depth past the first.
	void f_D1() { CMap *pItems = &mp_Items; fg_ByConstRefToPointer(pItems); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_ByConstRefToPointer', whose parameter '_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_D2() { CMap *pItems = &mp_Items; fg_GenericConstRef(pItems); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_GenericConstRef', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_D3() { CMap *pItems = &mp_Items; CMap **ppItems = &pItems; fg_ByPointerToPointer(ppItems); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is used here, through the variable that holds a pointer to it, in a way the names rule doesn't list (names rule N1f)
	void f_D4() { fg_ByRvaluePointer(&mp_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_ByRvaluePointer', whose parameter '_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_D5() { CMap *pItems = &mp_Items; CMap *const &rItems = pItems; fg_ByConstRefToPointer(rItems); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_ByConstRefToPointer', whose parameter '_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_D6() { CMap const *pItems = &mp_Items; fg_GenericConstRef(pItems); } // C: const where it is reached
	void f_D7() { CMap *pItems = &mp_Items; fg_ByConstRefToConstPointer(pItems); } // C
	DMibActorPhase(Destroy) void f_D8() { CMap *pItems = &mp_Items; fg_ByConstRefToPointer(pItems); } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_ByConstRefToPointer', whose parameter '_pItems', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)

	// Returned by a `co_return` or a `co_yield`.
	TCFuture<CMap *> f_R1() { CMap *pItems = &mp_Items; co_return pItems; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	TCFuture<CMap *> f_R2() { co_return &mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	TCGenerator<CMap *> f_R3() { co_yield &mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'yield_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) TCFuture<CMap *> f_R4() { co_return &mp_Items; } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'return_value', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)

	// The collection's data members: its representation.
	void f_P1() { mp_ppFirst = &mp_Pool.mp_pFirst; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_P2() { mp_pCount = &mp_Pool.mp_Count; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)
	void f_P3() { int const *pCount = &mp_Pool.mp_Count; (void)pCount; } // W: only read [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Pool' is declared to lose entries only in Destroy, but a data member of it is named here, its representation (names rule N1f)

	// What a list call gives of an entry is no view of the collection.
	void f_E1() { fg_TakeInt(mp_Items[1]); } // C
	void f_E2() { if (int *pValue = mp_Items.f_FindEqual(1)) fg_TakeIntPointer(pValue); } // C
	void f_E3() { mp_pValue = mp_Items.f_FindEqual(1); } // C
	void f_E4() { if (CE *pEntry = mp_Entries.f_FindEqual(1)) { fg_TakeEntry(*pEntry); mp_pEntry = pEntry; fg_TakeEntryPointer(&pEntry); } } // C
	void f_E5() { auto It = mp_Items.f_GetIterator(); fg_TakeInt(*It); } // C
	void f_E6() { for (int &Value : mp_Items) fg_TakeInt(Value); } // C

	// What an owner owns, through accesses with bodies: the own object's.
	NOwned::TCUniquePointer<CState> mp_pState;
	void f_O1() { mp_pState->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) void f_O2() { mp_pState->m_Items.f_Clear(); (*mp_pState).m_Items.f_Clear(); } // C

	// What a callee with a body gives of what it is given.
	void f_H1() { auto It = mp_Items.f_GetIterator(); auto Ref = std::ref(It); Ref.get().f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H2() { auto It = mp_Items.f_GetIterator(); auto Tuple = std::tie(It); std::get0(Tuple).f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H3() { auto Ref = std::ref(mp_Items); Ref.get().f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'ref', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
};
