// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A lookup captured into a closure that runs later, after the call that made it went on (not called where it is made,
// not given to a parameter declared DMibRunsGivenFunctionInPlace, not a local scope guard, not given to
// fg_DirectDispatch): its body is judged as after a suspension for what it captures of the data, reported at the use
// in the closure. Marks: T:W wrong code (the entry may be gone when the closure runs), T:C correct code. Cells: A what
// is captured, B how, C where the closure goes, D what the closure does with it, E closures the function that makes
// them judges. Stated limits: B5 (a lookup held in a captured struct) and C13 (a closure that isn't a coroutine) are
// silent; D6b (a phase flag tested first) is reported, as its plain coroutine twin is.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"

using namespace NMib::NStorage;
using namespace NMib::NFunction;

struct CValue
{
	int m_Value = 0;
	TCSharedPointer<bool> m_pDestroyed;
};

struct CMap
{
	CValue *f_FindEqual(int _Key);
	CValue &operator [] (int _Key);
};

struct CIterator
{
	CValue &operator * () const;
	CIterator &operator ++ ();
	bool operator != (CIterator const &_Other) const;
};

struct CIteratedMap
{
	CIterator begin();
	CIterator end();
};

struct COuterValue
{
	CMap m_Inner;
};

struct COuterMap
{
	COuterValue *f_FindEqual(int _Key);
};

struct CHold
{
	CValue *m_pValue;
};

struct CActorFunctorWeakHelper
{
	template <typename t_FFunction>
	TCFunction<TCFuture<int> ()> operator / (t_FFunction &&_fFunction) const;
};
extern CActorFunctorWeakHelper const &g_ActorFunctorWeak;

template <typename t_FFunction>
DMibKeepsGivenFunction void fg_Keep(t_FFunction _fFunction);

template <typename t_FFunction>
void fg_Unknown(t_FFunction &&_fFunction);

template <typename t_FFunction>
void fg_InPlace(DMibRunsGivenFunctionInPlace t_FFunction &&_fFunction)
{
	_fFunction();
}

TCFuture<int> fg_Suspend();
void fg_Read(CValue const *_pValue);

template <typename tf_FToDispatch>
TCFuture<int> fg_DirectDispatch(tf_FToDispatch &&_fDispatch);

struct COther : CActor
{
};

struct CApp : CPhaseActor
{
	CMap mp_Items;
	DMibActorEntries(Destroy) CMap mp_Kept;
	CIteratedMap mp_Iterated;
	COuterMap mp_Outer;
	int mp_Value = 0;
	TCFunction<TCFuture<int> ()> mp_fStored;
	TCActor<COther> mp_Other;

	// A: what is captured (by copy, given to g_Dispatch, used).
	void f_A1Lookup(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W A1
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which other calls of the actor can change or erase the data; look it up again, or re-validate it with fg_OnResume [malterlib-coroutine-actor-reference]
			}
		;
	}

	void f_A2EntryReference(int _Key)
	{
		auto &Entry = mp_Items[_Key];
		g_Dispatch / [pEntry = &Entry]() -> TCFuture<int>
			{
				co_return pEntry->m_Value; // T:W A2
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_A2bEntryCopied(int _Key)
	{
		auto &Entry = mp_Items[_Key];
		g_Dispatch / [Entry]() -> TCFuture<int>
			{
				co_return Entry.m_Value; // T:C A2b (a copy of the entry)
			}
		;
	}

	void f_A3Iterator()
	{
		auto It = mp_Iterated.begin();
		g_Dispatch / [It]() -> TCFuture<int>
			{
				co_return (*It).m_Value; // T:W A3
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'It' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_A4Derived(int _Key)
	{
		int *pPart = &mp_Items.f_FindEqual(_Key)->m_Value;
		g_Dispatch / [pPart]() -> TCFuture<int>
			{
				co_return *pPart; // T:W A4
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'pPart' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_A5Nested(int _Key)
	{
		auto *pOuter = mp_Outer.f_FindEqual(_Key);
		auto *pInner = pOuter->m_Inner.f_FindEqual(_Key);
		g_Dispatch / [pInner]() -> TCFuture<int>
			{
				co_return pInner->m_Value; // T:W A5
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pInner' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_A6Member()
	{
		int *pMember = &mp_Value;
		g_Dispatch / [pMember]() -> TCFuture<int>
			{
				co_return *pMember; // T:C A6 (a member, lives with the actor)
			}
		;
	}

	void f_A7Value(int _Key)
	{
		int Value = mp_Items[_Key].m_Value;
		g_Dispatch / [Value]() -> TCFuture<int>
			{
				co_return Value; // T:C A7
			}
		;
	}

	// B: how it is captured.
	void f_B2ByReference(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [&pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W B2 (also the local)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_B3InitCapture(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [pCopy = pValue]() -> TCFuture<int>
			{
				co_return pCopy->m_Value; // T:W B3
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pCopy' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_B3bInitLookup(int _Key)
	{
		g_Dispatch / [pValue = mp_Items.f_FindEqual(_Key)]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W B3b
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	TCFuture<int> f_B4CaptureOfCapture(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		co_await [pValue]() -> TCFuture<int>
			{
				g_Dispatch / [pValue]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
					{
						co_return pValue->m_Value; // T:W B4
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
					}
				;
				co_return 0;
			}
			()
		;
		co_return 0;
	}

	void f_B5Holder(int _Key)
	{
		CHold Hold{mp_Items.f_FindEqual(_Key)};
		g_Dispatch / [Hold]() -> TCFuture<int>
			{
				co_return Hold.m_pValue->m_Value; // T:W B5 (holder)
			}
		;
	}

	void f_B6DefaultCopy(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [=]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W B6
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_B7DefaultReference(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [&]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W B7
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	// C: where the closure goes.
	TCFuture<int> f_C1CalledAwaited(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		co_await [pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:C C1
			}
			()
		;
		co_return 0;
	}

	TCFuture<int> f_C1bCalledSuspends(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		co_await [pValue]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return pValue->m_Value; // T:W C1b
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
			()
		;
		co_return 0;
	}

	void f_C2InPlace(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		fg_InPlace
			(
				[pValue]() -> TCFuture<int>
				{
					co_return pValue->m_Value; // T:C C2
				}
			)
		;
	}

	void f_C3Member(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		mp_fStored = [pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W C3
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_C4Keeper(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		fg_Keep
			(
				[pValue]() -> TCFuture<int>
				{
					co_return pValue->m_Value; // T:W C4
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
				}
			)
		;
	}

	void f_C5Undeclared(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		fg_Unknown
			(
				[pValue]() -> TCFuture<int>
				{
					co_return pValue->m_Value; // T:W C5
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
				}
			)
		;
	}

	TCFunction<TCFuture<int> ()> f_C6Weak(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		return g_ActorFunctorWeak / [pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W C6
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_C8OtherActor(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch(mp_Other) / [pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W C8
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	auto f_C9Returned(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		return [pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W C9
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_C10Detached(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		(void)[pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:C C10 (runs in place up to its first suspension)
			}
			()
		;
	}

	void f_C11CallSafe(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		fg_CallSafe
			(
				[pValue]() -> TCFuture<int>
				{
					co_return pValue->m_Value; // T:C C11
				}
			)
		;
	}

	TCFuture<int> f_C12LocalCalled(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		auto fRead = [pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:C C12
			}
		;
		co_await fRead();
		co_return 0;
	}

	void f_C13PlainDispatch(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [pValue]
			{
				fg_Read(pValue); // T:W C13 (not a coroutine)
			}
		;
	}

	void f_C14Subscription(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		auto Subscription = g_ActorSubscription / [pValue]() -> TCFuture<int>
			{
				fg_Read(pValue); // T:W C14
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
				co_return 0;
			}
		;
	}

	TCFuture<int> f_C15AfterSuspension(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		co_await fg_Suspend();
		g_Dispatch / [pValue]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			{
				co_return pValue->m_Value; // T:W C15
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
		co_return 0;
	}

	// D: what the closure does with it.
	void f_D2ReLookUp(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [this, pValue, _Key]() mutable -> TCFuture<int>
			{
				pValue = mp_Items.f_FindEqual(_Key);
				if (!pValue)
					co_return 0;
				co_return pValue->m_Value; // T:C D2
			}
		;
	}

	void f_D3Flag(int _Key)
	{
		auto &Entry = mp_Items[_Key];
		g_Dispatch / [pEntry = &Entry, pDestroyed = Entry.m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pEntry->m_Value; // T:C D3
			}
		;
	}

	void f_D3bFlagLocal(int _Key)
	{
		auto &Entry = mp_Items[_Key];
		auto pDestroyed = Entry.m_pDestroyed;
		auto *pEntry = &Entry;
		g_Dispatch / [pEntry, pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pEntry->m_Value; // T:C D3b
			}
		;
	}

	void f_D3cOtherFlag(int _Key)
	{
		auto &Entry = mp_Items[_Key];
		auto &Other = mp_Items[_Key + 1];
		g_Dispatch / [pEntry = &Entry, pDestroyed = Other.m_pDestroyed]() -> TCFuture<int>
			{
				if (*pDestroyed)
					co_return 0;
				co_return pEntry->m_Value; // T:W D3c
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pEntry' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_D4Compares(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [this, pValue, _Key]() -> TCFuture<int>
			{
				if (pValue == mp_Items.f_FindEqual(_Key)) // T:C D4
					co_return 1;
				co_return 0;
			}
		;
	}

	void f_D4bNullTest(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [pValue]() -> TCFuture<int>
			{
				if (pValue) // T:C D4b
					co_return 1;
				co_return 0;
			}
		;
	}

	void f_D5PassesOn(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		g_Dispatch / [pValue]() -> TCFuture<int>
			{
				fg_Read(pValue); // T:W D5
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
				co_return 0;
			}
		;
	}

	void f_D6PhaseKept(int _Key)
	{
		auto *pValue = mp_Kept.f_FindEqual(_Key);
		g_Dispatch / [pValue]() -> TCFuture<int>
			{
				co_return pValue->m_Value; // T:W D6 (kept by Destroy, no guard)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}

	void f_D6bPhaseKeptGuarded(int _Key)
	{
		auto *pValue = mp_Kept.f_FindEqual(_Key);
		g_Dispatch / [this, pValue]() -> TCFuture<int>
			{
				if (f_IsDestroyed())
					co_return 0;
				co_return pValue->m_Value; // T:C D6b (Destroy tested first; a dispatch runs on the actor)
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
			}
		;
	}
	// E: closures the function that makes them judges (exempt from running later).
	TCFuture<int> f_E1DirectDispatch(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		co_return co_await fg_DirectDispatch
			(
				[pValue]() -> TCFuture<int>
				{
					co_return pValue->m_Value; // T:C E1 (runs here until it suspends)
				}
			)
		;
	}

	TCFuture<int> f_E2AsyncDestroyEarly(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		auto Cleanup = co_await fg_AsyncDestroy
			(
				[pValue]() -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
				{
					fg_Read(pValue); // T:C E2 (the making function judges it, and reports the capture: the await of fg_AsyncDestroy can suspend)
					co_return 0;
				}
			)
		;
		co_await fg_Move(Cleanup);
		co_await fg_Suspend();
		co_return 0;
	}

	TCFuture<int> f_E3AsyncDestroyLate(int _Key)
	{
		auto *pValue = mp_Items.f_FindEqual(_Key);
		auto Cleanup = co_await fg_AsyncDestroy
			(
				[pValue]() -> TCFuture<int> // T:W E3 (reported at the capture by the making function)
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'pValue' refers into the data of the actor and is used after a suspension, during which {{.*}}
				{
					fg_Read(pValue);
					co_return 0;
				}
			)
		;
		co_await fg_Suspend();
		co_await fg_Move(Cleanup);
		co_return 0;
	}
};
