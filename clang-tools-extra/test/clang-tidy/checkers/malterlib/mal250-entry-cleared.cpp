// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibActorEntryCleared(Member) on a pointer member (CONTRACTS.md §2.3, "D: a
// pointer member cleared with its entry"): the pointer holds null or an entry
// of Member, a collection of the same class that loses entries in normal
// operation, because every removal from Member clears it in the same
// synchronous step. Lines marked C must stay clean, W reported (by the check
// named), M are misuses reported at the declaration.

#include "malterlib-actor-phase.h"

namespace NCleared
{
	// As Malterlib's TCMap and TCLinkedList declare what is used here.
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using CKey = t_CKey;
		using CValue = t_CValue;
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue *f_FindEqual(t_CKey const &_Key) { return fg_ModelResult<t_CValue *>(*this); }
		t_CValue const *f_FindEqual(t_CKey const &_Key) const;
		bool f_Remove(t_CKey const &_Key);
		void f_Remove(t_CValue *_pValue);
		void f_Clear();
	};

	template <typename t_CValue>
	struct TCLinkedList
	{
		using CValue = t_CValue;
		t_CValue &f_GetFirst() { return *fg_ModelResult<t_CValue *>(*this); }
		t_CValue &f_Insert() { return *fg_ModelResult<t_CValue *>(*this); }
		void f_Remove(t_CValue &_Member);
		void f_Clear();
	};

	struct CEntry
	{
		int m_V = 0;
	};

	TCFuture<int> fg_Write();
	void fg_Other();

	struct CApp : CActor
	{
		TCMap<CStr, CEntry> mp_Items;
		DMibActorEntryCleared(mp_Items) CEntry *mp_pPrimary = nullptr;
		TCMap<CStr, CEntry> mp_Others;

		void fp_ClearPrimary();

		// C1 (DistributedTrust_Server.cpp:325-328): compared with the entry
		// removed, set to null, then removed.
		TCFuture<int> f_C1RemoveListenForm(CStr _Key)
		{
			if (auto *pEntry = mp_Items.f_FindEqual(_Key))
			{
				if (pEntry == mp_pPrimary)
					mp_pPrimary = nullptr;
				mp_Items.f_Remove(pEntry); // C
			}
			co_await fg_Write();
			co_return 0;
		}

		// C2 (DistributedTrust_Init.cpp:147-148): every entry removed, then
		// set to null in the same step.
		void f_C2ClearAll()
		{
			mp_Items.f_Clear(); // C
			mp_pPrimary = nullptr;
		}

		// C2b: set to null first.
		void f_C2bNullFirst()
		{
			mp_pPrimary = nullptr;
			mp_Items.f_Clear(); // C
		}

		// C3: the comparison kept in a local, the clearing after the removal: a
		// stated limit (the test isn't on the way to the clearing).
		TCFuture<int> f_C3NullAfterRemoval(CStr _Key)
		{
			auto *pEntry = mp_Items.f_FindEqual(_Key);
			if (!pEntry)
				co_return 0;
			bool bWasPrimary = pEntry == mp_pPrimary;
			mp_Items.f_Remove(pEntry); // C (stated limit: reported)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			if (bWasPrimary)
				mp_pPrimary = nullptr;
			co_return 0;
		}

		// C4 (DistributedTrust_Server.cpp:251): looked up after the
		// suspension, stored in the same step.
		TCFuture<int> f_C4SetPrimary(CStr _Key)
		{
			co_await fg_Write();
			auto *pEntry = mp_Items.f_FindEqual(_Key);
			if (pEntry)
				mp_pPrimary = pEntry; // C
			co_return 0;
		}

		// C5: the fix of DistributedTrust_Server.cpp:192 by the form of C1.
		TCFuture<int> f_C5AddWithRollback(CStr _Key)
		{
			mp_Items[_Key];
			auto Result = co_await fg_Write();
			if (!Result)
			{
				if (auto *pEntry = mp_Items.f_FindEqual(_Key))
				{
					if (pEntry == mp_pPrimary)
						mp_pPrimary = nullptr;
					mp_Items.f_Remove(pEntry); // C
				}
			}
			co_return 0;
		}

		// C5b: the same, removed by the key after the comparison with the
		// entry the key finds: a stated limit (a removal by key names no
		// entry the comparison can name).
		TCFuture<int> f_C5bByKey(CStr _Key)
		{
			mp_Items[_Key];
			auto Result = co_await fg_Write();
			if (!Result)
			{
				if (auto *pEntry = mp_Items.f_FindEqual(_Key); pEntry && pEntry == mp_pPrimary)
					mp_pPrimary = nullptr;
				mp_Items.f_Remove(_Key); // C (stated limit: reported)
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			}
			co_return 0;
		}

		// C6: `!=` with the removal on its true way, `!` around `==`.
		void f_C6NotEqual(CEntry *_pEntry, bool _bFlag)
		{
			auto *pEntry = mp_Items.f_FindEqual("A");
			if (pEntry && mp_pPrimary != pEntry)
				mp_Items.f_Remove(pEntry); // C
			if (pEntry && !(pEntry == mp_pPrimary))
				mp_Items.f_Remove(pEntry); // C
			(void)_pEntry;
			(void)_bFlag;
		}

		// W1 (DistributedTrust_Server.cpp:192, the real defect): the rollback
		// removes without clearing.
		TCFuture<int> f_W1RollbackWithoutClearing(CStr _Key)
		{
			mp_Items[_Key];
			auto Result = co_await fg_Write();
			if (!Result)
				mp_Items.f_Remove(_Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			co_return 0;
		}

		// W2: cleared, a suspension, then removed (f_C4SetPrimary can run in
		// between).
		TCFuture<int> f_W2SuspensionBetween(CStr _Key)
		{
			auto *pEntry = mp_Items.f_FindEqual(_Key);
			if (!pEntry)
				co_return 0;
			if (pEntry == mp_pPrimary)
				mp_pPrimary = nullptr;
			co_await fg_Write();
			if (auto *pAgain = mp_Items.f_FindEqual(_Key))
				mp_Items.f_Remove(pAgain); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			co_return 0;
		}

		// W3: another entry compared.
		void f_W3OtherEntryCompared(CStr _Key, CStr _Other)
		{
			auto *pOther = mp_Items.f_FindEqual(_Other);
			auto *pEntry = mp_Items.f_FindEqual(_Key);
			if (pOther == mp_pPrimary)
				mp_pPrimary = nullptr;
			mp_Items.f_Remove(pEntry); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}

		// W4: cleared on one way only.
		void f_W4ClearedOnOnePath(CStr _Key, bool _bFlag)
		{
			auto *pEntry = mp_Items.f_FindEqual(_Key);
			if (_bFlag && pEntry == mp_pPrimary)
				mp_pPrimary = nullptr;
			mp_Items.f_Remove(pEntry); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}

		// W5: an entry looked up before a suspension stored.
		TCFuture<int> f_W5StaleStore(CStr _Key)
		{
			auto *pEntry = mp_Items.f_FindEqual(_Key);
			co_await fg_Write();
			mp_pPrimary = pEntry; // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_pPrimary' is declared to point to an entry of 'mp_Items'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
			co_return 0;
		}

		// W6: cleared by a helper the body only calls (a stated limit: the
		// clearing must be in the removing body).
		void f_W6ClearedByHelper(CStr _Key)
		{
			fp_ClearPrimary();
			mp_Items.f_Remove(_Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}

		// W7: a copy kept across a suspension: coroutine-actor-reference reads
		// the pointer as an entry of the member where it is read, which nothing
		// keeps across a suspension.
		TCFuture<int> f_W7CopyKept()
		{
			auto *pPrimary = mp_pPrimary;
			co_await fg_Write();
			if (pPrimary)
				pPrimary->m_V = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'pPrimary' refers into the data of the actor and is used aft{{.*}}
			co_return 0;
		}

		// C10: read again after the suspension.
		TCFuture<int> f_C10ReadAgain()
		{
			co_await fg_Write();
			if (auto *pPrimary = mp_pPrimary)
				pPrimary->m_V = 1; // C
			co_return 0;
		}

		// W8: a cleanup lambda that forgets.
		void f_W8CleanupWithoutClearing(CStr _Key)
		{
			auto fCleanup = [this, _Key]
				{
					mp_Items.f_Remove(_Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
				}
			;
			fCleanup();
		}

		// W9: a call between the clearing and the removal (it can run code
		// that sets the pointer again).
		void f_W9CallBetween(CStr _Key)
		{
			mp_pPrimary = nullptr;
			fg_Other();
			mp_Items.f_Remove(_Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}

		// W10: read between the removal and the clearing after it.
		int f_W10ReadBetween()
		{
			mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			int V = mp_pPrimary ? mp_pPrimary->m_V : 0;
			mp_pPrimary = nullptr;
			return V;
		}

		// W11: the pointer set from another member's entry, and to what isn't
		// an entry.
		void f_W11Foreign(CStr _Key, CEntry *_pEntry)
		{
			mp_pPrimary = mp_Others.f_FindEqual(_Key); // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_pPrimary' is declared to point to an entry of 'mp_Items'{{.*}}
			mp_pPrimary = _pEntry; // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_pPrimary' is declared to point to an entry of 'mp_Items'{{.*}}
		}

		// W12: another object's member removed from, this object's pointer
		// cleared.
		void f_W12OtherObject(CApp &_Other)
		{
			mp_pPrimary = nullptr;
			_Other.mp_Items.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}

		// C7: another object's pointer cleared with its member.
		void f_C7OtherObjectCleared(CApp &_Other)
		{
			_Other.mp_Items.f_Clear(); // C
			_Other.mp_pPrimary = nullptr;
		}

		// C8: the read after the clearing, in the same step (the credit: an
		// entry where it is read).
		CEntry *f_C8Read()
		{
			if (mp_pPrimary)
				return mp_pPrimary; // C
			return nullptr;
		}

		// W13: the member moved out (a removal of every entry), not cleared.
		void f_W13MovedOut()
		{
			auto Moved = static_cast<TCMap<CStr, CEntry> &&>(mp_Items); // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Items' loses an entry here, but 'mp_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			(void)Moved;
		}

		// W14: a removal through a pointer to the member, which nothing follows:
		// reported where the pointer is formed.
		void f_W14PointerToMember()
		{
			auto pItems = &CApp::mp_Items; // W // STOPPED (the switch): the earlier implementation reported it; the local rule does not
			mp_pPrimary = nullptr;
			(this->*pItems).f_Clear();
		}

		// C11: a number member written between the clearing and the removal.
		void f_C11NumberBetween()
		{
			mp_pPrimary = nullptr;
			m_nRemoved = 1;
			mp_Items.f_Clear(); // C
		}
		int m_nRemoved = 0;

		// C9: in the constructor and the destructor nothing is needed.
		CApp()
		{
			mp_Items.f_Clear(); // C
		}
		~CApp()
		{
			mp_Items.f_Clear(); // C
		}
	};

	// WebSocketActor.cpp:1022-1024: a reference to the first element compared
	// by its address, set to null, then the element removed by reference; and
	// :1046-1047.
	struct CSegments : CActor
	{
		TCLinkedList<CEntry> mp_Segments;
		DMibActorEntryCleared(mp_Segments) CEntry *mp_pLast = nullptr;

		void f_Consume(int _n)
		{
			while (_n--)
			{
				auto &Head = mp_Segments.f_GetFirst();
				if (&Head == mp_pLast)
					mp_pLast = nullptr;
				mp_Segments.f_Remove(Head); // C // STOPPED (the switch): the local rule reports it; the mark says C
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Segments' loses an entry here, but 'mp_pLast', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			}
		}
		void f_Release()
		{
			mp_Segments.f_Clear(); // C
			mp_pLast = nullptr;
		}
		void f_Append()
		{
			auto &Segment = mp_Segments.f_Insert();
			mp_pLast = &Segment; // C
		}
		void f_ConsumeForgets()
		{
			auto &Head = mp_Segments.f_GetFirst();
			mp_Segments.f_Remove(Head); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Segments' loses an entry here, but 'mp_pLast', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
	};

	// The misuses (reported at the declaration; nothing credited).
	struct CMisuses : CActor
	{
		TCMap<CStr, CEntry> mp_Items;
		int m_Number = 0;
		DMibActorEntryCleared(mp_Items) CEntry &mp_rEntry; // M: a reference
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_rEntry' is declared to be cleared with the entry of 'mp_{{.*}}
		DMibActorEntryCleared(mp_Missing) CEntry *mp_pMissing = nullptr; // M: no such member
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_pMissing' is declared to be cleared with the entry of 'm{{.*}}
		DMibActorEntryCleared(m_Number) CEntry *mp_pNumber = nullptr; // M: not a collection of CEntry
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_pNumber' is declared to be cleared with the entry of 'm_{{.*}}
		DMibActorEntryCleared(mp_Items) int *mp_pInt = nullptr; // M: not an element type
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_pInt' is declared to be cleared with the entry of 'mp_It{{.*}}
		DMibActorEntryCleared(mp_Items) mutable CEntry *mp_pMutable = nullptr; // M: mutable
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_pMutable' is declared to be cleared with the entry of 'm{{.*}}
		DMibActorEntryCleared(mp_Items) static CEntry *ms_pStatic; // M: static
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'ms_pStatic' is declared to be cleared with the entry of 'mp{{.*}}
		DMibActorEntryCleared(mp_Items) DMibActorEntriesOf(mp_Items) CEntry *mp_pBoth = nullptr; // M: both
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'mp_pBoth' is declared to be cleared with the entry of 'mp_I{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: 'mp_pBoth' is declared to hold entries of 'mp_Items' (DMibAc{{.*}}
		void f_Parameter(DMibActorEntryCleared(mp_Items) CEntry *_pEntry); // M: a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_pEntry' is declared to be cleared with the entry of 'mp_It{{.*}}
		CMisuses(CEntry &_Entry) : mp_rEntry(_Entry) {}
	};

	// Allowed: a class that never removes from the member.
	struct CNeverRemoves : CActor
	{
		TCMap<CStr, CEntry> mp_Items;
		DMibActorEntryCleared(mp_Items) CEntry *mp_pFirst = nullptr;
		void f_Add(CStr _Key)
		{
			mp_pFirst = &mp_Items[_Key]; // C
		}
	};
}
