// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 354, entries-of finding 1 and stable-members finding 1: an INIT
// CAPTURE is a local variable declared with its initializer, for every list
// and every kind of view. By copy a new local holding a copy of the view,
// followed as `auto J = It;` is; by non-const reference a local reference,
// reported at the binding as `auto &r = ...;` is, for annotated slots and
// annotated collections alike (the one classification, formsView). Lines
// marked // W must warn, // C must stay clean.
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
namespace NR354I
{
	template <typename T> struct TCVector
	{
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator == (CIterator const &) const; };
		struct CConstIterator { T const &operator * () const; };
		T &operator [] (int);
		T const &operator [] (int) const;
		CIterator f_GetIterator();
		CConstIterator f_GetIterator() const;
		T *m_pData;
	};
	template <typename T> struct TCIndex
	{
		using value_type = T;
		TCIndex();
		T &f_Get(int _Index);
		T const &f_Get(int _Index) const;
		void f_Insert(CEntry *_p);
		int f_Count() const;
	};
}
struct CApp : CPhaseActor
{
	CApp()
	{
		auto It = mp_Fixed.f_GetIterator();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		[this, J = It] { mp_Leak = J; }(); // W (not reported by 26f5f16ff3ef): a handle copied into an init capture leaves into a member in the constructor
		[this, J = It] { int Read = *J; (void)Read; }(); // C: read in the constructor
	}
	void f_Control()
	{
		auto It = mp_Fixed.f_GetIterator();
		*It = 5; // W: control: written through a handle
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in {{.*}}
	}
	void f_CopyCapture()
	{
		auto It = mp_Fixed.f_GetIterator();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		[It] { *It = 6; }(); // W: control: a plain capture by copy
	}
	void f_InitCapture()
	{
		auto It = mp_Fixed.f_GetIterator();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		[J = It] { *J = 7; }(); // W (not reported by 26f5f16ff3ef): an init capture by copy of a handle
	}
	void f_InitCaptureDirect()
	{
		[J = mp_Fixed.f_GetIterator()] { *J = 8; }(); // W (not reported by 26f5f16ff3ef): an init capture of what a call gives
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}
	void f_InitCaptureRead()
	{
		auto It = mp_Fixed.f_GetIterator();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		[J = It] { int Read = *J; (void)Read; }(); // C: read through an init capture
	}
	void f_Collection()
	{
		[&rIndex = mp_Index, this] { rIndex.f_Insert(mp_Scratch.f_FindEqual(1)); }(); // W (not reported by 26f5f16ff3ef): an init capture by reference of a collection, an insert
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
		[&rIndex = mp_Index] { rIndex = NR354I::TCIndex<CEntry *>(); }(); // W (not reported by 26f5f16ff3ef): a whole-collection assignment
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
		[&rIndex = mp_Index]() mutable { rIndex.f_Insert(nullptr); }(); // W (not reported by 26f5f16ff3ef): a mutable lambda
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
		[&rIndex = mp_Index] { (void)rIndex.f_Count(); }(); // W (not reported by 26f5f16ff3ef): by reference, read only, still a non-const local reference
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given he{{.*}}
		[&rIndex = static_cast<NR354I::TCIndex<CEntry *> const &>(mp_Index)] { (void)rIndex.f_Count(); }(); // C: by reference to const
		[Copy = mp_Index]() mutable { Copy.f_Insert(nullptr); }(); // C: a copy
		auto &rControl = mp_Index; // W: control: a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where w{{.*}}
		(void)rControl;
	}
	DMibSetInConstructor NR354I::TCVector<int> mp_Fixed;
	NR354I::TCVector<int>::CIterator mp_Leak;
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Pool;
	TCMap<int, CEntry> mp_Scratch;
	DMibActorEntriesOf(mp_Pool) NR354I::TCIndex<CEntry *> mp_Index;
};
