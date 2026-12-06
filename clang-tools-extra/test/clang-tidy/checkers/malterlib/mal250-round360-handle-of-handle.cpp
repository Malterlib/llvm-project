// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 360, stable-members finding 1 (a regression against the pre-work
// build): "judged by what it gives" is an ALLOW-LIST for list A's handles.
// A const member function of a handle reads only when its result can't
// refer back into the data; another handle by value, Malterlib's
// `CIterator::f_GetIterator() const` (Malterlib_Container_LinkedList.h,
// Map/Malterlib_Container_Map_Iterator.h), is followed as a handle (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR360H
{
	template <typename t_CData>
	struct TCLinkedList
	{
		struct CIterator
		{
			CIterator f_GetIterator() const;
			void f_Remove();
			t_CData *f_GetCurrent() const;
			t_CData *operator -> () const;
			explicit operator bool () const;
			void operator ++ ();
		};
		struct CIteratorConst
		{
			CIteratorConst f_GetIterator() const;
			t_CData const *f_GetCurrent() const;
			t_CData const *operator -> () const;
			explicit operator bool () const;
			void operator ++ ();
		};
		CIterator f_GetIterator();
		CIteratorConst f_GetIterator() const;
		t_CData *f_FindFirst();
		t_CData const *f_FindFirst() const;
		void f_Clear();
	};
	template <typename t_CData>
	struct TCVector
	{
		struct CIterator
		{
			t_CData &operator * () const;
			t_CData *operator -> () const;
			void operator ++ ();
			bool operator != (CIterator const &) const;
			CIterator f_Copy() const;
		};
		struct CIteratorConst
		{
			t_CData const &operator * () const;
			void operator ++ ();
			bool operator != (CIteratorConst const &) const;
		};
		CIterator begin();
		CIteratorConst begin() const;
		CIterator end();
		CIteratorConst end() const;
		t_CData &operator [] (int);
		t_CData const &operator [] (int) const;
		void f_Clear();
		void f_Insert(int);
	};
}
struct CList : CPhaseActor
{
	CList()
	{
		auto It = mp_List.f_GetIterator();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_List' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		mp_SavedB = It.f_GetIterator(); // W (not reported by c394e821a4bb): in a constructor another handle from a const member function leaves into a member
	}
	TCFuture<int> f_Use()
	{
		int const *p = mp_List.f_FindFirst();
		co_await fg_Suspend();
		co_return *p; // C: credited, every change of mp_List is reported
	}
	void f_Control() { auto It = mp_List.f_GetIterator(); It.f_Remove(); } // W control
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_List' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	void f_Copy() { auto It = mp_List.f_GetIterator(); auto It2 = It.f_GetIterator(); It2.f_Remove(); } // W (not reported by c394e821a4bb): removed through another handle from a const member function
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_List' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	void f_CopyCtor() { auto It = mp_List.f_GetIterator(); auto It2 = It; It2.f_Remove(); } // W control: a copy
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_List' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	void f_Chain() { mp_List.f_GetIterator().f_GetIterator().f_Remove(); } // W (not reported by c394e821a4bb): the same, chained
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_List' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	bool f_Read() { auto It = mp_List.f_GetIterator(); return bool(It.f_GetIterator()); } // C: another handle only tested
	void f_ReadCount() { auto It = mp_List.f_GetIterator(); ++It; } // C: stepped
	DMibSetInConstructor NR360H::TCLinkedList<int> mp_List;
	NR360H::TCLinkedList<int>::CIterator mp_SavedB;
};
struct CNested : CPhaseActor
{
	TCFuture<int> f_Use()
	{
		int const *p = &mp_Fixed[0][0];
		co_await fg_Suspend();
		co_return *p; // C: credited
	}
	void f_Loop() { for (auto &Inner : mp_Fixed) Inner.f_Insert(1); } // W control
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_Arrow() { auto It = mp_Fixed.begin(); It->f_Insert(1); } // W control
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_CopyArrow() { auto It = mp_Fixed.begin(); It.f_Copy()->f_Insert(1); } // W (not reported by c394e821a4bb): through `->` of another handle from a const member function
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_CopyStar() { auto It = mp_Fixed.begin(); (*It.f_Copy()).f_Insert(1); } // W (not reported by c394e821a4bb): through `*` of it
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	DMibSetInConstructor NR360H::TCVector<NR360H::TCVector<int>> mp_Fixed;
};
// The test header's mirror of Malterlib's linked list (NodeStableContainers).
struct CHeader : CPhaseActor
{
	void f_Copy() { auto It = mp_List.f_GetIterator(); auto It2 = It.f_GetIterator(); It2.f_Remove(); } // W: f_GetIterator() has no const twin, a change at once
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_List' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	DMibSetInConstructor NMib::NContainer::TCLinkedList<int> mp_List;
};
