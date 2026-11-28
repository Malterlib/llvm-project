// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// What never changes while the actor lives: reached from a member that is
// const itself or DMibSetInConstructor, held by value in the actor, through
// what is part of it, is kept across suspensions on every way it is looked up;
// what is reached past a pointer, an owner that isn't a buffer, a view or a
// mutable member is judged as before.

#include "malterlib-concurrency.h"
#define DMibActorEntries(...) [[clang::annotate("malterlib-actor-entries", #__VA_ARGS__)]]
#define DMibActorEntriesOf(d_Member) [[clang::annotate("malterlib-actor-entries-of", #d_Member)]]

namespace NStable
{
	template <typename t_CValue>
	struct TCVector
	{
		TCVector();
		TCVector(TCVector const &_Other);
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue *begin();
		t_CValue *end();
		t_CValue const *begin() const;
		t_CValue const *end() const;
		t_CValue const *f_GetArray() const;
		unsigned long f_GetLen() const;
		void f_Insert(t_CValue const &_Value);
		void f_Clear();
	};

	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue *f_FindEqual(t_CKey const &_Key);
		t_CValue const *f_FindEqual(t_CKey const &_Key) const;
		t_CValue &operator [] (t_CKey const &_Key);
		void f_Remove(t_CKey const &_Key);
	};

	template <typename t_CType>
	struct TCUniquePointer
	{
		t_CType *operator -> () const;
		t_CType &operator * () const;
		void f_Clear();
	};
}

using NStable::TCVector;

TCFuture<int> fg_Suspend();

struct CText
{
	char const *m_pText = nullptr;
};

struct COperation
{
	int m_Type = 0;
	CText const *m_pTable = nullptr;
};

struct CMigration
{
	CText const *m_pFrom = nullptr;
	CText const *m_pTo = nullptr;
	int m_Steps = 0;
	TCVector<COperation> m_Operations;
};

// Declared to return a part of the collection it is given (DMibReturnsPart):
// credited by that declaration alone (VERIFY-GRAMMAR E).
CMigration const *fg_Find(DMibReturnsPart() TCVector<CMigration> const &_Migrations, int _Steps)
{
	for (auto const &Migration : _Migrations)
	{
		if (Migration.m_Steps == _Steps)
			return &Migration;
	}
	return nullptr;
}
// The same, not declared so.
CMigration const *fg_FindUndeclared(TCVector<CMigration> const &_Migrations, int _Steps)
{
	for (auto const &Migration : _Migrations)
	{
		if (Migration.m_Steps == _Steps)
			return &Migration;
	}
	return nullptr;
}

CMigration const *fg_FindNamed(TCVector<CMigration> const &_Migrations, CText const &_From);
int const *fg_PickAny(TCVector<int> const &_Values, struct CStableActor const &_Actor);

struct CHolderState
{
	TCVector<int> const m_Values;
	TCVector<int> m_Plain;
	mutable TCVector<int> m_Cache;
	TCVector<int> *m_pValues = nullptr;
};

struct CStableActor : CActor
{
	CStableActor(TCVector<CMigration> _Migrations)
		: mp_Migrations(fg_Move(_Migrations))
		, mp_Annotated(mp_Migrations)
	{
	}

	// Declared to give an entry of the const member (DMibActorEntriesOf on
	// its result).
	DMibActorEntriesOf(mp_Migrations) CMigration const *fp_Find(int _Steps) const
	{
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_Steps == _Steps)
				return &Migration;
		}
		return nullptr;
	}

	// The same, not declared so.
	CMigration const *fp_FindUndeclared(int _Steps) const
	{
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_Steps == _Steps)
				return &Migration;
		}
		return nullptr;
	}

	// Helpers not declared to give a part or an entry: what they give isn't
	// credited, whatever their bodies.
	TCFuture<int> f_UndeclaredHelpers()
	{
		CMigration const *pFree = fg_FindUndeclared(mp_Migrations, 1);
		CMigration const *pMember = fp_FindUndeclared(1);
		co_await fg_Suspend();
		co_return pFree->m_Steps + pMember->m_Steps; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pFree' refers into the data of the actor and is used after {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:30: warning: 'pMember' refers into the data of the actor and is used afte{{.*}}
	}

	// An entry accessor of the collection, a declared owner, called on the
	// const member.
	TCFuture<int> f_MemberCall()
	{
		CMigration const *pMigration = mp_Migrations.begin();
		co_await fg_Suspend();
		co_return pMigration->m_Steps;
	}

	// Clean: a const member function of it declared to give a pointer to its
	// element type gives an entry of it, whatever its name.
	TCFuture<int> f_UnlistedAccessor()
	{
		CMigration const *pMigration = mp_Migrations.f_GetArray();
		co_await fg_Suspend();
		co_return pMigration->m_Steps;
	}

	// A reference a subscript gives, and a pointer to a nested collection of
	// the element, which is part of it.
	TCFuture<int> f_Subscript()
	{
		auto const &Migration = mp_Migrations[0];
		co_await fg_Suspend();
		int Steps = Migration.m_Steps;
		for (auto const &Operation : Migration.m_Operations)
			Steps += Operation.m_Type;
		co_return Steps;
	}

	// A free function given only what never changes.
	TCFuture<int> f_FreeFunction()
	{
		CMigration const *pMigration = fg_Find(mp_Migrations, 1);
		co_await fg_Suspend();
		co_return pMigration ? pMigration->m_Steps : 0;
	}

	// A member function of the actor whose body gives an element.
	TCFuture<int> f_OwnMemberFunction()
	{
		CMigration const *pMigration = fp_Find(1);
		co_await fg_Suspend();
		co_return pMigration ? pMigration->m_Steps : 0;
	}

	// A loop over it that suspends, and a pointer the loop assigns.
	TCFuture<int> f_Loop()
	{
		CMigration const *pFound = nullptr;
		int Steps = 0;
		for (auto const &Migration : mp_Migrations)
		{
			co_await fg_Suspend();
			Steps += Migration.m_Steps;
			if (Migration.m_Steps == 1)
				pFound = &Migration;
		}
		co_await fg_Suspend();
		co_return Steps + (pFound ? pFound->m_Steps : 0);
	}

	// Declared to change only in its constructors, also through a local
	// reference to const.
	TCFuture<int> f_Annotated()
	{
		auto const &Migrations = mp_Annotated;
		CMigration const *pMigration = &Migrations[0];
		co_await fg_Suspend();
		co_return pMigration->m_Steps;
	}

	// What a member of a member held by value that is const holds.
	TCFuture<int> f_NestedConst()
	{
		int const *pValue = &mp_State.m_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
	}

	// A const member held by value whose members aren't const themselves.
	TCFuture<int> f_ConstHolder()
	{
		int const *pValue = &mp_ConstState.m_Plain[0];
		co_await fg_Suspend();
		co_return *pValue;
	}

	// A const map's entry is kept, also when it holds pointers.
	TCFuture<int> f_ConstMap()
	{
		CMigration const *pMigration = mp_Index.f_FindEqual(1);
		co_await fg_Suspend();
		co_return pMigration ? pMigration->m_Steps : 0;
	}

	// Must still warn: what a pointer member of what never changes points to,
	// read before the suspension, is apart from it.
	TCFuture<int> f_PointerValue()
	{
		CText const *pFrom = mp_Migrations[0].m_pFrom;
		co_await fg_Suspend();
		co_return pFrom->m_pText[0];
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pFrom' refers into the data of the actor and is used after {{.*}}
	}

	// Must still warn: a member that isn't const or annotated, on each way.
	TCFuture<int> f_PlainMemberCall()
	{
		CMigration const *pMigration = mp_Plain.f_GetArray();
		co_await fg_Suspend();
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	TCFuture<int> f_PlainSubscript()
	{
		auto const &Migration = mp_Plain[0];
		co_await fg_Suspend();
		co_return Migration.m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Migration' refers into the data of the actor and is used af{{.*}}
	}

	TCFuture<int> f_PlainFreeFunction()
	{
		CMigration const *pMigration = fg_Find(mp_Plain, 1);
		co_await fg_Suspend();
		co_return pMigration ? pMigration->m_Steps : 0;
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	TCFuture<int> f_PlainLoop()
	{
		int Steps = 0;
		for (auto const &Migration : mp_Plain)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: the loop goes on over the data of the actor after a suspensi{{.*}}
		{
			co_await fg_Suspend();
			Steps += Migration.m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Migration' refers into the data of the actor and is used af{{.*}}
		}
		co_return Steps;
	}

	// Must still warn: a mutable member of what is const.
	TCFuture<int> f_Mutable()
	{
		int const *pValue = &mp_ConstState.m_Cache[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must still warn: through a pointer member of what is const.
	TCFuture<int> f_ThroughPointer()
	{
		int const *pValue = &(*mp_ConstState.m_pValues)[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must still warn: what a unique or shared owner that is const owns.
	TCFuture<int> f_UniqueOwner()
	{
		int const *pValue = &(*mp_pValues)[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_SharedOwner()
	{
		int const *pValue = &(*mp_pShared)[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must still warn: a const member in an entry of a collection that isn't,
	// which can be removed.
	TCFuture<int> f_InEntry()
	{
		int const *pValue = &mp_States[1].m_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must still warn: a free function also given what can change, or what is
	// reached past a pointer.
	TCFuture<int> f_FreeFunctionGivenObject()
	{
		int const *pValue = fg_PickAny(mp_Values, *this);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_FreeFunctionGivenPointee()
	{
		CMigration const *pMigration = fg_FindNamed(mp_Migrations, *mp_Migrations[0].m_pFrom);
		co_await fg_Suspend();
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	DMibActorEntries(Destroy) TCVector<CMigration> const mp_Migrations;
	DMibSetInConstructor TCVector<CMigration> mp_Annotated;
	TCVector<CMigration> mp_Plain;
	TCVector<int> const mp_Values;
	CHolderState mp_State;
	CHolderState const mp_ConstState;
	NStable::TCUniquePointer<TCVector<int>> const mp_pValues;
	TCSharedPointer<TCVector<int>> const mp_pShared;
	NStable::TCMap<int, CHolderState> mp_States;
	NStable::TCMap<int, CMigration> const mp_Index;
};

// Must still warn: a const member reached through a pointer the actor holds.
struct CPointedActor : CActor
{
	TCFuture<int> f_Read()
	{
		int const *pValue = &m_pState->m_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	CHolderState *m_pState = nullptr;
};
