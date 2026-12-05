// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// MAL-250 (c): an actor's vector members that are set only in the constructor,
// whose elements hold pointers to static data; a pointer to an element held
// across a suspension. Modeled on the schema migrations of
// CPostgresDatabaseBackendActor (fg_PostgresFindMigration).

#include "malterlib-concurrency.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
#define DMibActorEntries(...) [[clang::annotate("malterlib-actor-entries", #__VA_ARGS__)]]
#define DMibActorEntriesOf(d_Member) [[clang::annotate("malterlib-actor-entries-of", #d_Member)]]

namespace NMal250
{
	template <typename t_CValue>
	struct TCVector
	{
		TCVector();
		TCVector(TCVector const &_Other);
		t_CValue &f_Insert(t_CValue const &_Value) { return fg_ModelResult<t_CValue &>(*this); }
		t_CValue *begin();
		t_CValue *end();
		t_CValue const *begin() const;
		t_CValue const *end() const;
		unsigned f_GetLen() const;
		void f_Clear();
	};
}

using NMal250::TCVector;

struct CVersion
{
	int m_ID;
};

static constexpr CVersion gc_Version1{1};
static constexpr CVersion gc_Version2{2};

// Holds pointers to static data.
struct CMigration
{
	CVersion const *m_pFrom = nullptr;
	CVersion const *m_pTo = nullptr;
	int m_Steps = 0;
};

// Holds only values.
struct CValueMigration
{
	int m_From = 0;
	int m_To = 0;
	int m_Steps = 0;
};

TCFuture<int> fg_Execute(int _Step);

// Declared to return a part of the collection it is given (DMibReturnsPart):
// what a call gives is credited by that declaration alone (VERIFY-GRAMMAR E).
CMigration const *fg_FindMigration(DMibReturnsPart() TCVector<CMigration> const &_Migrations, int _From, int _To)
{
	for (auto const &Migration : _Migrations)
	{
		if (Migration.m_pFrom->m_ID == _From && Migration.m_pTo->m_ID == _To)
			return &Migration;
	}
	return nullptr;
}

CValueMigration const *fg_FindValueMigration(DMibReturnsPart() TCVector<CValueMigration> const &_Migrations, int _From, int _To)
{
	for (auto const &Migration : _Migrations)
	{
		if (Migration.m_From == _From && Migration.m_To == _To)
			return &Migration;
	}
	return nullptr;
}

// Not const, set only in the constructor, elements hold pointers.
// The same, not declared so: what it gives isn't credited, whatever its body.
CMigration const *fg_FindMigrationUndeclared(TCVector<CMigration> const &_Migrations, int _From, int _To)
{
	for (auto const &Migration : _Migrations)
	{
		if (Migration.m_pFrom->m_ID == _From && Migration.m_pTo->m_ID == _To)
			return &Migration;
	}
	return nullptr;
}

struct CMutablePointers : CActor
{
	CMutablePointers()
	{
		mp_Migrations.f_Insert(CMigration{&gc_Version1, &gc_Version2, 3});
	}

	CMigration const *fp_FindMigration(int _From, int _To) const
	{
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_pFrom->m_ID == _From && Migration.m_pTo->m_ID == _To)
				return &Migration;
		}
		return nullptr;
	}

	TCFuture<int> f_ByFreeFunction(int _From, int _To)
	{
		CMigration const *pMigration = fg_FindMigration(mp_Migrations, _From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	TCFuture<int> f_ByMemberFunction(int _From, int _To)
	{
		CMigration const *pMigration = fp_FindMigration(_From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	TCFuture<int> f_ByLoop(int _From, int _To)
	{
		CMigration const *pMigration = nullptr;
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_pFrom->m_ID == _From && Migration.m_pTo->m_ID == _To)
				pMigration = &Migration;
		}
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	TCVector<CMigration> mp_Migrations;
};

// Declared const, elements hold pointers to const static data.
struct CConstPointers : CActor
{
	CConstPointers()
		: mp_Migrations(fs_Migrations())
	{
	}

	static TCVector<CMigration> fs_Migrations();

	// Declared to give an entry of the const member (DMibActorEntriesOf on
	// its result): an entry that never changes, by the declaration alone.
	DMibActorEntriesOf(mp_Migrations) CMigration const *fp_FindMigration(int _From, int _To) const
	{
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_pFrom->m_ID == _From && Migration.m_pTo->m_ID == _To)
				return &Migration;
		}
		return nullptr;
	}

	// The same, not declared so.
	CMigration const *fp_FindMigrationUndeclared(int _From, int _To) const
	{
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_pFrom->m_ID == _From && Migration.m_pTo->m_ID == _To)
				return &Migration;
		}
		return nullptr;
	}

	TCFuture<int> f_ByFreeFunction(int _From, int _To)
	{
		CMigration const *pMigration = fg_FindMigration(mp_Migrations, _From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
	}

	TCFuture<int> f_ByMemberFunction(int _From, int _To)
	{
		CMigration const *pMigration = fp_FindMigration(_From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
	}

	TCFuture<int> f_ByUndeclaredFreeFunction(int _From, int _To)
	{
		CMigration const *pMigration = fg_FindMigrationUndeclared(mp_Migrations, _From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps; // W a helper not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used af{{.*}}
	}

	TCFuture<int> f_ByUndeclaredMemberFunction(int _From, int _To)
	{
		CMigration const *pMigration = fp_FindMigrationUndeclared(_From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps; // W a member function not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used af{{.*}}
	}

	TCFuture<int> f_ByLoop(int _From, int _To)
	{
		CMigration const *pMigration = nullptr;
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_pFrom->m_ID == _From && Migration.m_pTo->m_ID == _To)
				pMigration = &Migration;
		}
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
	}

	DMibActorEntries(Destroy) TCVector<CMigration> const mp_Migrations;
};

// Not const, elements hold only values.
struct CMutableValues : CActor
{
	CMutableValues()
	{
		mp_Migrations.f_Insert(CValueMigration{1, 2, 3});
	}

	TCFuture<int> f_ByFreeFunction(int _From, int _To)
	{
		CValueMigration const *pMigration = fg_FindValueMigration(mp_Migrations, _From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	TCFuture<int> f_ByLoop(int _From, int _To)
	{
		CValueMigration const *pMigration = nullptr;
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_From == _From && Migration.m_To == _To)
				pMigration = &Migration;
		}
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	TCVector<CValueMigration> mp_Migrations;
};

// Declared const, elements hold only values.
struct CConstValues : CActor
{
	CConstValues()
		: mp_Migrations(fs_Migrations())
	{
	}

	static TCVector<CValueMigration> fs_Migrations();

	DMibActorEntriesOf(mp_Migrations) CValueMigration const *fp_FindMigration(int _From, int _To) const
	{
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_From == _From && Migration.m_To == _To)
				return &Migration;
		}
		return nullptr;
	}

	TCFuture<int> f_ByFreeFunction(int _From, int _To)
	{
		CValueMigration const *pMigration = fg_FindValueMigration(mp_Migrations, _From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
	}

	TCFuture<int> f_ByMemberFunction(int _From, int _To)
	{
		CValueMigration const *pMigration = fp_FindMigration(_From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
	}

	TCFuture<int> f_ByLoop(int _From, int _To)
	{
		CValueMigration const *pMigration = nullptr;
		for (auto const &Migration : mp_Migrations)
		{
			if (Migration.m_From == _From && Migration.m_To == _To)
				pMigration = &Migration;
		}
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
	}

	// A member function call directly on the const member, the case
	// holdsOnlyValues is written for.
	TCFuture<int> f_ByMemberCall()
	{
		CValueMigration const *pMigration = mp_Migrations.begin();
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
	}

	DMibActorEntries(Destroy) TCVector<CValueMigration> const mp_Migrations;
};

// The same direct member call on a const member whose elements hold pointers.
struct CConstPointersMemberCall : CActor
{
	CConstPointersMemberCall()
		: mp_Migrations(fs_Migrations())
	{
	}

	static TCVector<CMigration> fs_Migrations();

	TCFuture<int> f_ByMemberCall()
	{
		CMigration const *pMigration = mp_Migrations.begin();
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
	}

	TCVector<CMigration> const mp_Migrations;
};

// Declared to never lose entries (DMibActorEntries() of the actor-phase
// annotations), which a vector that moves its elements when added to doesn't
// make a kept lookup.
#define DMibActorEntries(...) [[clang::annotate("malterlib-actor-entries", #__VA_ARGS__)]]

struct CNeverLoses : CActor
{
	CNeverLoses()
	{
		mp_Migrations.f_Insert(CMigration{&gc_Version1, &gc_Version2, 3});
	}

	TCFuture<int> f_ByFreeFunction(int _From, int _To)
	{
		CMigration const *pMigration = fg_FindMigration(mp_Migrations, _From, _To);
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	TCFuture<int> f_ByMemberCall()
	{
		CMigration const *pMigration = mp_Migrations.begin();
		co_await fg_Execute(0);
		co_return pMigration->m_Steps;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
	}

	DMibActorEntries() TCVector<CMigration> mp_Migrations;
};

// The real code exactly (CPostgresDatabaseBackendActor::f_ApplySchema in
// Malterlib7 mal-166 0606478): the members are set in the constructor's
// initializers and never changed, and are not const; the elements hold
// pointers to const strings in static storage and vectors of such
// descriptions; a destroy guard is held. The real code keeps an index across
// the await and looks the elements up again after it (f_ApplySchemaIndex,
// accepted); the author wanted one of the pointer forms after it, which also
// use NextSchema, a reference from a subscript, after the await.
namespace NMal250Real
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
	};

	struct CStr
	{
		bool operator == (CStr const &_Other) const;
	};
}

struct CSchemaOperation
{
	int m_Type = 0;
	NMal250Real::CStr const *m_pTableName = nullptr;
	NMal250Real::CStr const *m_pSql = nullptr;
};

struct CSchemaTable
{
	NMal250Real::CStr const *m_pName = nullptr;
	NMal250Real::TCVector<NMal250Real::CStr const *> m_Columns;
};

struct CSchemaVersion
{
	NMal250Real::CStr const &f_ID() const;
	void const *m_pSchema = nullptr;
	NMal250Real::CStr const *m_pID = nullptr;
	unsigned long m_nTables = 0;
	NMal250Real::TCVector<CSchemaTable> m_Tables;
};

struct CSchemaMigration
{
	NMal250Real::CStr const *m_pFromVersionID = nullptr;
	NMal250Real::CStr const *m_pToVersionID = nullptr;
	NMal250Real::TCVector<CSchemaOperation> m_Operations;
};

struct CSchemaSource
{
	NMal250Real::TCVector<CSchemaVersion> f_DescribeVersions() const;
	NMal250Real::TCVector<CSchemaMigration> f_DescribeMigrations() const;
};

TCFuture<int> fg_ApplyMigrationOperations(int _Client, CSchemaMigration const &_Migration, CSchemaVersion const &_Target);
TCFuture<int> fg_SyncAdditiveSchema(int _Client, CSchemaVersion const &_Target);
void fg_ApplyToPlannedSchema(CSchemaVersion &_Planned, CSchemaOperation const &_Operation, CSchemaVersion const &_Target);

unsigned long fg_FindMigrationIndex(NMal250Real::TCVector<CSchemaMigration> const &_Migrations, NMal250Real::CStr const &_From, NMal250Real::CStr const &_To)
{
	for (auto const &Migration : _Migrations)
	{
		if (*Migration.m_pFromVersionID == _From && *Migration.m_pToVersionID == _To)
			return (unsigned long)(&Migration - _Migrations.f_GetArray());
	}
	return (unsigned long)-1;
}

CSchemaMigration const *fg_FindMigrationPointer(DMibReturnsPart() NMal250Real::TCVector<CSchemaMigration> const &_Migrations, NMal250Real::CStr const &_From, NMal250Real::CStr const &_To)
{
	for (auto const &Migration : _Migrations)
	{
		if (*Migration.m_pFromVersionID == _From && *Migration.m_pToVersionID == _To)
			return &Migration;
	}
	return nullptr;
}

#define DMibActorPhaseGuard(...) [[clang::annotate("malterlib-actor-phase-guard", #__VA_ARGS__)]]

struct CDestroyGuard
{
	~CDestroyGuard();
};

struct CRealSchemaBackend : CActor
{
	DMibActorPhaseGuard(Destroy) TCFuture<CDestroyGuard> f_CheckDestroyedOnResume() const;

	CRealSchemaBackend(CSchemaSource const *_pSource)
		: mp_SchemaVersions(_pSource->f_DescribeVersions())
		, mp_SchemaMigrations(_pSource->f_DescribeMigrations())
	{
	}

	CSchemaMigration const *fp_FindMigration(NMal250Real::CStr const &_From, NMal250Real::CStr const &_To) const
	{
		for (auto const &Migration : mp_SchemaMigrations)
		{
			if (*Migration.m_pFromVersionID == _From && *Migration.m_pToVersionID == _To)
				return &Migration;
		}
		return nullptr;
	}

	// As the real code: an index across the await.
	TCFuture<int> f_ApplySchemaIndex(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			unsigned long iMigration = fg_FindMigrationIndex(mp_SchemaMigrations, PreviousSchema.f_ID(), NextSchema.f_ID());
			if (iMigration != (unsigned long)-1)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, mp_SchemaMigrations[iMigration], NextSchema);
				auto const &TargetSchema = mp_SchemaVersions[iSchemaVersion];
				for (auto const &Operation : mp_SchemaMigrations[iMigration].m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, TargetSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, mp_SchemaVersions[iSchemaVersion]);
		}
		co_return 0;
	}

	// The pointer form by a free function given the collection; its returns,
	// bound to the arguments, are of the collection only, so what f_ID()
	// gives doesn't count.
	TCFuture<int> f_ApplySchemaFree(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = fg_FindMigrationPointer(mp_SchemaMigrations, PreviousSchema.f_ID(), NextSchema.f_ID());
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'NextSchema' refers into the data of the actor and is used a{{.*}}
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	// The pointer form by a member function of the actor.
	TCFuture<int> f_ApplySchemaMember(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = fp_FindMigration(PreviousSchema.f_ID(), NextSchema.f_ID());
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'NextSchema' refers into the data of the actor and is used a{{.*}}
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	// The pointer form by a loop in the coroutine.
	TCFuture<int> f_ApplySchemaLoop(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = nullptr;
			for (auto const &Migration : mp_SchemaMigrations)
			{
				if (*Migration.m_pFromVersionID == PreviousSchema.f_ID() && *Migration.m_pToVersionID == NextSchema.f_ID())
					pMigration = &Migration;
			}
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'pMigration' refers into the data of the actor and is used a{{.*}}
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'NextSchema' refers into the data of the actor and is used a{{.*}}
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	int mp_Client = 0;
	NMal250Real::TCVector<CSchemaVersion> mp_SchemaVersions;
	NMal250Real::TCVector<CSchemaMigration> mp_SchemaMigrations;
};

// The same with the members declared const.
struct CRealSchemaBackendConst : CActor
{
	DMibActorPhaseGuard(Destroy) TCFuture<CDestroyGuard> f_CheckDestroyedOnResume() const;

	CRealSchemaBackendConst(CSchemaSource const *_pSource)
		: mp_SchemaVersions(_pSource->f_DescribeVersions())
		, mp_SchemaMigrations(_pSource->f_DescribeMigrations())
	{
	}

	DMibActorEntriesOf(mp_SchemaMigrations) CSchemaMigration const *fp_FindMigration(NMal250Real::CStr const &_From, NMal250Real::CStr const &_To) const
	{
		for (auto const &Migration : mp_SchemaMigrations)
		{
			if (*Migration.m_pFromVersionID == _From && *Migration.m_pToVersionID == _To)
				return &Migration;
		}
		return nullptr;
	}

	// As the real code: an index across the await.
	TCFuture<int> f_ApplySchemaIndex(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			unsigned long iMigration = fg_FindMigrationIndex(mp_SchemaMigrations, PreviousSchema.f_ID(), NextSchema.f_ID());
			if (iMigration != (unsigned long)-1)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, mp_SchemaMigrations[iMigration], NextSchema);
				auto const &TargetSchema = mp_SchemaVersions[iSchemaVersion];
				for (auto const &Operation : mp_SchemaMigrations[iMigration].m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, TargetSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, mp_SchemaVersions[iSchemaVersion]);
		}
		co_return 0;
	}

	// The pointer form by a free function given the collection; its returns,
	// bound to the arguments, are of the collection only, so what f_ID()
	// gives doesn't count.
	TCFuture<int> f_ApplySchemaFree(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = fg_FindMigrationPointer(mp_SchemaMigrations, PreviousSchema.f_ID(), NextSchema.f_ID());
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	// The pointer form by a member function of the actor.
	TCFuture<int> f_ApplySchemaMember(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = fp_FindMigration(PreviousSchema.f_ID(), NextSchema.f_ID());
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	// The pointer form by a loop in the coroutine.
	TCFuture<int> f_ApplySchemaLoop(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = nullptr;
			for (auto const &Migration : mp_SchemaMigrations)
			{
				if (*Migration.m_pFromVersionID == PreviousSchema.f_ID() && *Migration.m_pToVersionID == NextSchema.f_ID())
					pMigration = &Migration;
			}
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	int mp_Client = 0;
	NMal250Real::TCVector<CSchemaVersion> const mp_SchemaVersions;
	DMibActorEntries(Destroy) NMal250Real::TCVector<CSchemaMigration> const mp_SchemaMigrations;
};

// The same with the members declared DMibSetInConstructor, which the
// coroutine keeps what it looks up in like const ones; malterlib-actor-phase
// accepts its uses, which would be valid on a const member: a subscript that
// isn't const, whose const twin exists, only read.
struct CRealSchemaBackendAnnotated : CActor
{
	DMibActorPhaseGuard(Destroy) TCFuture<CDestroyGuard> f_CheckDestroyedOnResume() const;

	CRealSchemaBackendAnnotated(CSchemaSource const *_pSource)
		: mp_SchemaVersions(_pSource->f_DescribeVersions())
		, mp_SchemaMigrations(_pSource->f_DescribeMigrations())
	{
	}

	DMibActorEntriesOf(mp_SchemaMigrations) CSchemaMigration const *fp_FindMigration(NMal250Real::CStr const &_From, NMal250Real::CStr const &_To) const
	{
		for (auto const &Migration : mp_SchemaMigrations)
		{
			if (*Migration.m_pFromVersionID == _From && *Migration.m_pToVersionID == _To)
				return &Migration;
		}
		return nullptr;
	}

	// As the real code: an index across the await.
	TCFuture<int> f_ApplySchemaIndex(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			unsigned long iMigration = fg_FindMigrationIndex(mp_SchemaMigrations, PreviousSchema.f_ID(), NextSchema.f_ID());
			if (iMigration != (unsigned long)-1)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, mp_SchemaMigrations[iMigration], NextSchema);
				auto const &TargetSchema = mp_SchemaVersions[iSchemaVersion];
				for (auto const &Operation : mp_SchemaMigrations[iMigration].m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, TargetSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, mp_SchemaVersions[iSchemaVersion]);
		}
		co_return 0;
	}

	// The pointer form by a free function given the collection; its returns,
	// bound to the arguments, are of the collection only, so what f_ID()
	// gives doesn't count.
	TCFuture<int> f_ApplySchemaFree(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = fg_FindMigrationPointer(mp_SchemaMigrations, PreviousSchema.f_ID(), NextSchema.f_ID());
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	// The pointer form by a member function of the actor.
	TCFuture<int> f_ApplySchemaMember(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = fp_FindMigration(PreviousSchema.f_ID(), NextSchema.f_ID());
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	// The pointer form by a loop in the coroutine.
	TCFuture<int> f_ApplySchemaLoop(unsigned long _iCurrent)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		for (unsigned long iSchemaVersion = _iCurrent + 1; iSchemaVersion < mp_SchemaVersions.f_GetLen(); ++iSchemaVersion)
		{
			auto const &PreviousSchema = mp_SchemaVersions[iSchemaVersion - 1];
			auto const &NextSchema = mp_SchemaVersions[iSchemaVersion];
			CSchemaVersion PlannedPreviousSchema = PreviousSchema;
			CSchemaMigration const *pMigration = nullptr;
			for (auto const &Migration : mp_SchemaMigrations)
			{
				if (*Migration.m_pFromVersionID == PreviousSchema.f_ID() && *Migration.m_pToVersionID == NextSchema.f_ID())
					pMigration = &Migration;
			}
			if (pMigration)
			{
				co_await fg_ApplyMigrationOperations(mp_Client, *pMigration, NextSchema);
				for (auto const &Operation : pMigration->m_Operations)
					fg_ApplyToPlannedSchema(PlannedPreviousSchema, Operation, NextSchema);
			}
			co_await fg_SyncAdditiveSchema(mp_Client, NextSchema);
		}
		co_return 0;
	}

	int mp_Client = 0;
	DMibSetInConstructor NMal250Real::TCVector<CSchemaVersion> mp_SchemaVersions;
	DMibActorEntries(Destroy) DMibSetInConstructor NMal250Real::TCVector<CSchemaMigration> mp_SchemaMigrations;
};
