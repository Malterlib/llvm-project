// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// (Assignment 61 item 3: with the phase rows, their removals are the events the pointers are verified against: the same lines.)

// DMibActorEntryCleared(m_Listen) and a VIEW of the member (`f_Entries()`). A range-based `for` over the view (as in
// DistributedTrust_Server.cpp f_EnumListens and DistributedTrust_Init.cpp f_Init, which only read) is no removal: the
// range of a range-based `for` is taken as the loop does: it makes the begin iterator, whose uses are followed as any
// iterator's (and the loop variable's when `*` of it gives the iterator itself), and the end, only compared with.
// W: reported; C: clean.

#include "malterlib-actor-phase.h"

namespace NViews
{
	struct CEndSentinel {};
	// As Malterlib's TCMap: an entries view whose iterator gives a node (f_Key, f_Value) through `*`, the free begin
	// and end of Malterlib_Core_Misc.h.
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		struct CNode
		{
			t_CKey const &f_Key() const;
			t_CValue &f_Value();
		};
		struct CIterator
		{
			explicit operator bool () const;
			operator CNode * () const;
			CNode *operator -> () const;
			void operator ++ ();
			void f_Remove();
			bool operator == (CEndSentinel const &) const;
		};
		t_CValue *f_FindEqual(t_CKey const &_Key) { return fg_ModelResult<t_CValue *>(*this); }
		bool f_Remove(t_CKey const &_Key);
		t_CValue &operator [] (t_CKey const &_Key);
		CIterator f_GetIterator();
		struct CEntries
		{
			CEntries(TCMap &_Map) : mp_Map(_Map) {}
			CIterator f_GetIterator() { return mp_Map.f_GetIterator(); }

		protected:
			TCMap &mp_Map;
		};
		CEntries f_Entries() & { return *this; }
	};
	// A view whose iterator is what `*` of it gives.
	template <typename t_CKey, typename t_CValue>
	struct TCSelfMap
	{
		struct CIterator
		{
			explicit operator bool () const;
			CIterator &operator * ();
			void operator ++ ();
			void f_Remove();
			t_CKey const &f_Key() const;
			bool operator == (CEndSentinel const &) const;
		};
		CIterator f_GetIterator();
		struct CEntries
		{
			CEntries(TCSelfMap &_Map) : mp_Map(_Map) {}
			CIterator f_GetIterator() { return mp_Map.f_GetIterator(); }

		protected:
			TCSelfMap &mp_Map;
		};
		CEntries f_Entries() & { return *this; }
	};
	template <typename tf_CContainer>
	auto begin(tf_CContainer &&_Container) -> decltype(_Container.f_GetIterator());
	template <typename tf_CContainer>
	CEndSentinel end(tf_CContainer &&_Container);

	struct CListenState { int m_SendWindowBytes = 0; };
	void fg_Give(TCMap<int, CListenState>::CEntries _Entries);
	struct CTrust : CActor
	{
		TCMap<int, CListenState> m_Listen;
		DMibActorEntryCleared(m_Listen) CListenState *m_pPrimaryListen = nullptr;
		TCSelfMap<int, CListenState> m_Self;
		DMibActorEntryCleared(m_Self) CListenState *m_pPrimarySelf = nullptr;
		TCMap<int, int> m_Listens;
		TCFuture<int> f_EnumListens()
		{
			for (auto &ListenEntry : m_Listen.f_Entries()) // C
				m_Listens[ListenEntry.f_Key()] = ListenEntry.f_Value().m_SendWindowBytes;
			co_return 0;
		}
		TCFuture<int> f_Init()
		{
			for (auto &ListenEntry : m_Listen.f_Entries()) // C
			{
				auto &Address = ListenEntry.f_Key();
				auto &Listen = ListenEntry.f_Value();
				m_Listens[Address] = Listen.m_SendWindowBytes;
			}
			co_return 0;
		}
		void f_IterateView()
		{
			for (auto Iter = m_Listen.f_Entries().f_GetIterator(); Iter; ++Iter) // C
				m_Listens[Iter->f_Key()] = 1;
		}
		void f_RemoveThroughViewIterator()
		{
			for (auto Iter = m_Listen.f_Entries().f_GetIterator(); Iter; ++Iter)
				Iter.f_Remove(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Listen' loses an entry here, but 'm_pPrimaryListen', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
		void f_RemoveThroughLoopVariable()
		{
			for (auto &Entry : m_Self.f_Entries())
				Entry.f_Remove(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Self' loses an entry here, but 'm_pPrimarySelf', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
		void f_RemoveInLoop()
		{
			for (auto &ListenEntry : m_Listen.f_Entries())
				m_Listen.f_Remove(ListenEntry.f_Key()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'm_Listen' loses an entry here, but 'm_pPrimaryListen', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
		void f_GiveView()
		{
			fg_Give(m_Listen.f_Entries()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_Listen' loses an entry here, but 'm_pPrimaryListen', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
	};
}
