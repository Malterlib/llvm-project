// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A member declared DMibSetInConstructor is changed only by the constructors
// and the destructor of its class: verified as const would be, what
// coroutines keep across suspensions as what never changes. A member that is
// const itself the compiler verifies.

#include "malterlib-concurrency.h"

namespace NSetInConstructor
{
	template <typename t_CValue>
	struct TCVector
	{
		TCVector();
		TCVector(TCVector const &_Other);
		TCVector(TCVector &&_Other);
		TCVector &operator = (TCVector const &_Other);
		TCVector &operator = (TCVector &&_Other);
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue *begin();
		t_CValue *end();
		t_CValue const *begin() const;
		t_CValue const *end() const;
		unsigned long f_GetLen() const;
		void f_Insert(t_CValue const &_Value);
		void f_Clear();

		struct CIterator
		{
			t_CValue &operator * () const;
			t_CValue *operator -> () const;
			CIterator &operator ++ ();
			explicit operator bool () const;
		};
		struct CConstIterator
		{
			t_CValue const &operator * () const;
			t_CValue const *operator -> () const;
			CConstIterator &operator ++ ();
			explicit operator bool () const;
		};
		CIterator f_GetIterator();
		CConstIterator f_GetIterator() const;
		void f_Remove(CIterator const &_Iterator);
	};
}

using NSetInConstructor::TCVector;

void fg_Fill(TCVector<int> &_Values);
int fg_Sum(TCVector<int> const &_Values);

struct CEntry
{
	int m_Value = 0;
	int f_Get() const;
	int &f_Value();
	int const &f_Value() const;
};

void fg_Change(CEntry &_Entry);
void fg_Read(CEntry const &_Entry);

struct CState
{
	CState();
	CState(CState &&_Other);
	CState &operator = (CState &&_Other);

	DMibSetInConstructor TCVector<int> m_Values;
	int m_Count = 0;
};

// One whose copy, move and assignment are defaulted.
struct CDefaultState
{
	DMibSetInConstructor TCVector<int> m_Values;
	int m_Count = 0;
};

struct CApp : CActor
{
	// Made: in a constructor, also in a lambda it calls where it is made.
	CApp(TCVector<int> _Values)
		: mp_Values(fg_Move(_Values))
	{
		mp_Values.f_Insert(1);
		[&] { mp_Values.f_Insert(2); }();
		fg_Fill(mp_Values);
		const_cast<TCVector<int> &>(mp_Const).f_Clear();
	}

	// Ended: in the destructor.
	~CApp()
	{
		mp_Values.f_Clear();
	}

	// Read through what is const, or by a member function that is const.
	int f_Read() const
	{
		return mp_Values[0] + int(mp_Values.f_GetLen()) + fg_Sum(mp_Values);
	}

	int f_ReadThroughAlias()
	{
		auto const &Values = mp_Values;
		int Sum = 0;
		for (int Value : Values)
			Sum += Value;
		return Sum + (sizeof(mp_Values[0]) > 0 ? 1 : 0);
	}

	// A cast of a const member that is only read changes nothing.
	int f_CastRead()
	{
		return int(const_cast<TCVector<int> &>(mp_Const).f_GetLen());
	}

	// Changed in a member function.
	void f_Insert()
	{
		mp_Values.f_Insert(3);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	void f_Assign()
	{
		mp_Values = TCVector<int>();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	// What a const member would allow: a call that isn't const with a const
	// twin whose result is only read, also through what it gives in turn.
	int f_Subscript()
	{
		auto const &Entry = mp_Entries[1];
		fg_Read(mp_Entries[2]);
		int Copy = mp_Entries[3].f_Value();
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Entries' is declared to change only while its object is {{.*}}
		return mp_Values[0] + Entry.m_Value + mp_Entries[0].f_Get() + Copy;
	}

	// What a call with a const twin gives, changed.
	void f_SubscriptAssigned()
	{
		mp_Values[0] = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	void f_SubscriptAlias()
	{
		auto &Entry = mp_Entries[0];
		Entry.m_Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Entries' is declared to change only while its object is {{.*}}
	}

	void f_SubscriptGiven()
	{
		fg_Change(mp_Entries[0]);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Entries' is declared to change only while its object is {{.*}}
	}

	void f_SubscriptThroughResult()
	{
		mp_Entries[0].f_Value() = 2;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Entries' is declared to change only while its object is {{.*}}
	}

	// An iterator that isn't const, only read through, and changed through or
	// given to what removes.
	int f_IteratorRead()
	{
		int Sum = 0;
		for (auto iEntry = mp_Entries.f_GetIterator(); iEntry; ++iEntry)
			Sum += iEntry->m_Value + (*iEntry).f_Get();
		for (auto *pEntry = mp_Entries.begin(); pEntry != mp_Entries.end(); ++pEntry)
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'mp_Entries' is declared to change only while its object is made (DMibSetInConstructor), but is chan{{.*}}
			Sum += pEntry->m_Value;
		for (auto &Entry : mp_Entries)
			Sum += Entry.m_Value;
		return Sum;
	}

	void f_IteratorWrite()
	{
		auto iEntry = mp_Entries.f_GetIterator();
		iEntry->m_Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Entries' is declared to change only while its object is {{.*}}
	}

	void f_IteratorRemove()
	{
		auto iEntry = mp_Entries.f_GetIterator();
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Entries' is declared to change only while its object is made (DMibSetInConstructor), but is chan{{.*}}
		mp_Entries.f_Remove(iEntry);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Entries' is declared to change only while its object is {{.*}}
	}

	void f_PointerWrite()
	{
		auto *pEntry = mp_Entries.begin();
		pEntry->m_Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Entries' is declared to change only while its object is {{.*}}
	}

	void f_LoopWrite()
	{
		for (auto &Entry : mp_Entries)
			Entry.m_Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Entries' is declared to change only while its object is {{.*}}
	}

	// Through a reference to it that isn't to const.
	void f_Alias()
	{
		auto &Values = mp_Values;
		Values.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	// Given to what can change it.
	void f_Given()
	{
		fg_Fill(mp_Values);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	// A lambda made in a constructor that isn't called there runs later.
	void f_Later();

	// The object that holds one replaced or moved from by its defaulted
	// operations.
	void f_ReplaceHolder()
	{
		mp_Default = CDefaultState();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}

	CDefaultState f_TakeHolder()
	{
		CDefaultState Taken(fg_Move(mp_Default));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		// Clean: the local moved out is the function's own.
		return Taken;
	}

	// Not by operations of its own, whose bodies are checked where they are
	// (CState::CState(CState &&)).
	void f_ReplaceOwnHolder()
	{
		mp_State = CState();
		CState Taken(fg_Move(mp_State));
	}

	// Changed through the object that holds it, outside its class's
	// constructors.
	void f_ChangeInHolder()
	{
		mp_State.m_Values.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
	}

	// The const of a member that is const itself cast away and changed
	// through the cast: reported, as before this work (restored after the
	// audit of the differential).
	void f_CastAway()
	{
		const_cast<TCVector<int> &>(mp_Const).f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what they look up in it across suspe{{.*}}
	}

	void f_CastAwayAddress()
	{
		*const_cast<int *>(&mp_ConstArray[0]) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_ConstArray' is const, which coroutines rely on to keep what they look up in it across {{.*}}
	}

	// The member itself moved out.
	TCVector<int> f_TakeValues()
	{
		TCVector<int> Taken(fg_Move(mp_Values));
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
		return Taken;
	}

	DMibSetInConstructor TCVector<int> mp_Values;
	DMibSetInConstructor TCVector<CEntry> mp_Entries;
	TCVector<int> const mp_Const;
	int const mp_ConstArray[2] = {1, 2};
	CState mp_State;
	CDefaultState mp_Default;
	TCVector<int> mp_Plain;
};

struct CLater : CActor
{
	CLater()
	{
		m_fLater = [this] { mp_Values.f_Clear(); };
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Values' is declared to change only while its object is m{{.*}}
	}

	TCFunction<void ()> m_fLater;
	DMibSetInConstructor TCVector<int> mp_Values;
};

// A constructor of a derived class isn't one of the class that declares it.
struct CDerived : CState
{
	CDerived()
	{
		m_Values.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
	}
};

CState::CState()
{
	m_Values.f_Insert(1);
}

CState::CState(CState &&_Other)
	: m_Values(fg_Move(_Other.m_Values))
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
{
}
