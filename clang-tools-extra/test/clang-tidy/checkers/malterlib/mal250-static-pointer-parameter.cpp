// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=CAPTURE -std=c++20-or-later %s malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// MAL-250 (b): a coroutine given the address of a static constexpr global,
// used after a suspension and as a cache key (so it can't be taken by value).
// Modeled on CPostgresTransactionActor::fp_WarmPrepared*.

#include "malterlib-actor-phase.h"

struct CDescription
{
	int m_QueryID;
	DMibStaticStorage char const *m_pSql; // What the description points to is static too: loaded through a parameter declared so, it is credited only so (round 321, C30).
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:32: warning: 'm_pSql' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
};

static constexpr CDescription gc_SelectUsers{1, "SELECT * FROM Users"};
static constexpr CDescription gc_SelectGroups{2, "SELECT * FROM Groups"};

struct CCache
{
	bool f_Contains(CDescription const *_pKey) const;
	void f_Insert(CDescription const *_pKey, int _Statement);
};

TCFuture<int> fg_Prepare(char const *_pSql);
extern CCache g_Cache;

// A free coroutine.
TCFuture<int> fg_Warm(CDescription const *_pDescription)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: TCFuture coroutine 'fg_Warm' uses '_pDescription' after a su{{.*}}
{
	co_await fg_Prepare(_pDescription->m_pSql);
	g_Cache.f_Insert(_pDescription, _pDescription->m_QueryID);
	co_return 0;
}

TCFuture<int> fg_WarmAll()
{
	co_await fg_Warm(&gc_SelectUsers);
	co_await fg_Warm(&gc_SelectGroups);
	co_return 0;
}

// A member function of an actor, called on the own object.
struct CTransactionActor : CActor
{
	TCFuture<int> fp_Warm(CDescription const *_pDescription)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: TCFuture coroutine 'fp_Warm' is a member function of actor '{{.*}}
	{
		if (mp_Cache.f_Contains(_pDescription))
			co_return 0;
		auto Statement = co_await fg_Prepare(_pDescription->m_pSql);
		mp_Cache.f_Insert(_pDescription, Statement);
		co_return 0;
	}

	TCFuture<int> f_Select()
	{
		co_await fp_Warm(&gc_SelectUsers);
		co_return 0;
	}

	CCache mp_Cache;
};

// The closest existing exemption: a class that allows unsafe this, by type.
struct CStaticDescription : CAllowUnsafeThis
{
	int m_QueryID;
	char const *m_pSql;
};

static constexpr CStaticDescription gc_SelectRoles{{}, 3, "SELECT * FROM Roles"};

TCFuture<int> fg_WarmAllowed(CStaticDescription const *_pDescription)
{
	co_await fg_Prepare(_pDescription->m_pSql);
	co_return _pDescription->m_QueryID;
}

TCFuture<int> fg_WarmAllowedAll()
{
	co_return co_await fg_WarmAllowed(&gc_SelectRoles);
}

// The real code exactly (CPostgresTransactionActor::fp_WarmPrepared* in
// Malterlib7 mal-166 0606478): the description comes from an inline constexpr
// variable template through the m_pDescription field of an operation that
// actor calls pass by value; the callers dereference the field and pass the
// address on, on the own object and through a static generator's object; the
// warm function holds a destroy guard and gives the pointer on to another
// actor's member function and to a cache keyed by it.
template <int t_QueryID>
inline constexpr CDescription gc_OperationDescription = {t_QueryID, "SELECT 1"};

struct COperation
{
	CDescription const *m_pDescription = nullptr; // Required, and in static storage since backends cache by its address
	int m_Value = 0;
};

template <int t_QueryID>
COperation fg_Operation(int _Value)
{
	COperation Operation;
	Operation.m_pDescription = &gc_OperationDescription<t_QueryID>;
	Operation.m_Value = _Value;
	return Operation;
}

struct CBackendActor : CActor
{
	int fp_EnsurePrepared(CDescription const *_pDescription);
};

struct CDestroyGuard
{
	~CDestroyGuard();
};

struct CRealTransactionActor : CActor
{
	TCFuture<CDestroyGuard> f_CheckDestroyedOnResume() const;

	TCFuture<int> fp_WarmPrepared(CDescription const *_pDescription)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: TCFuture coroutine 'fp_WarmPrepared' is a member function of{{.*}}
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();

		auto Entry = co_await mp_Backend(&CBackendActor::fp_EnsurePrepared, _pDescription);
		if (Entry == 0)
			co_return 0;

		if (mp_Cache.f_Contains(_pDescription))
			co_return 0;

		co_await fg_Prepare(_pDescription->m_pSql);

		mp_Cache.f_Insert(_pDescription, Entry);

		co_return 0;
	}

	TCFuture<int> f_Insert(COperation _Operation)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		if (_Operation.m_pDescription)
		{
			auto const &Description = *_Operation.m_pDescription;
			co_await fg_Prepare(Description.m_pSql);
			co_await fp_WarmPrepared(&Description).f_Wrap();
		}
		co_return 0;
	}

	static TCFuture<int> fs_Select(CRealTransactionActor *_pTransaction, COperation _Operation)
	{
		auto const &Description = *_Operation.m_pDescription;
		co_await fg_Prepare(Description.m_pSql);
		co_await _pTransaction->fp_WarmPrepared(&Description).f_Wrap();
		co_return 0;
	}

	TCActor<CBackendActor> mp_Backend;
	CCache mp_Cache;
};

TCFuture<int> fg_UseOperations(TCActor<CRealTransactionActor> _Transaction)
{
	co_return co_await _Transaction(&CRealTransactionActor::f_Insert, fg_Operation<5>(1));
}

// The earlier form of the PostgreSQL connection release (Malterlib7 SQL
// 859f9c7), which the author rewrote into a non-coroutine that makes the
// subscription: an actor member coroutine given an entry of a pool whose
// entries stay until the actor is destroyed.
struct CPoolEntry
{
	int m_Client = 0;
	bool m_bConnected = false;
};

struct CPoolBackendActor : CActor
{
	TCFuture<int> fp_ReleaseConnection(CPoolEntry *_pEntry)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: TCFuture coroutine 'fp_ReleaseConnection' is a member functi{{.*}}
	{
		if (!_pEntry)
			co_return 0;
		co_await fg_Prepare("RESET");
		_pEntry->m_bConnected = true;
		co_return 0;
	}

	TCFuture<int> f_Checkout()
	{
		CPoolEntry &Entry = mp_ConnectionPool.f_Insert();
		co_await fp_ReleaseConnection(&Entry);
		co_return 0;
	}

	struct CPool
	{
		CPoolEntry &f_Insert();
	};
	CPool mp_ConnectionPool;
};

// MAL-250 piece 3: DMibStaticStorage, on a pointer or reference parameter,
// member or variable, or on a function of its result: what it points or
// refers to is null or has static storage duration, so a coroutine can keep
// it across suspensions; malterlib-actor-phase verifies what is given to it.
struct CStaticHolder
{
	CDescription const *m_pDescription = nullptr;
};

CStaticHolder g_Holder;
thread_local CDescription gt_Description{4, "SELECT 4"};
CDescription const *fg_Opaque();
void fg_ResetDescription(CDescription const *&_pDescription);

// Clean: the free coroutine and the actor member function given it.
TCFuture<int> fg_WarmStatic(DMibStaticStorage CDescription const *_pDescription)
{
	co_await fg_Prepare(_pDescription->m_pSql);
	g_Cache.f_Insert(_pDescription, _pDescription->m_QueryID);
	co_return 0;
}

// A function declared to give what is static.
DMibStaticStorage CDescription const *fg_Find(int _QueryID)
{
	if (_QueryID == 1)
		return &gc_SelectUsers;
	if (_QueryID == 2)
		return nullptr;
	CDescription const *pFound = fg_Opaque();
	return pFound;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:9: warning: 'fg_Find' is declared to give what has static storage durati{{.*}}
}

struct COperationStatic
{
	DMibStaticStorage CDescription const *m_pDescription = &gc_SelectUsers;
	int m_Value = 0;
};

// Given by a forwarding reference, `tf_CKey &&`, which deduces a reference
// to what isn't const: what the body does with it.
template <typename tf_CKey>
bool fg_Contains(tf_CKey &&_Key)
{
	return _Key != nullptr;
}

template <typename tf_CKey>
void fg_Store(tf_CKey &&_Key, CDescription const *_pOther)
{
	_Key = _pOther;
}

struct CStaticTransactionActor : CActor
{
	// Clean: read by a template given it by a forwarding reference; reported
	// where one assigns it what isn't shown to be static.
	bool f_Forwarded(COperationStatic &_Operation, CDescription const *_pOther)
	{
		fg_Store(_Operation.m_pDescription, _pOther);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but i{{.*}}
		return fg_Contains(_Operation.m_pDescription);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:22: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but i{{.*}}
	}

	TCFuture<int> fp_WarmStatic(DMibStaticStorage CDescription const *_pDescription)
	{
		if (mp_Cache.f_Contains(_pDescription))
			co_return 0;
		auto Statement = co_await fg_Prepare(_pDescription->m_pSql);
		mp_Cache.f_Insert(_pDescription, Statement);
		co_return 0;
	}

	// Clean: what is static, null, what is declared so, also through `*` and
	// `&` again, a member of what is static, what a function declared so gives.
	TCFuture<int> f_Given(COperationStatic _Operation)
	{
		co_await fp_WarmStatic(&gc_SelectUsers);
		co_await fp_WarmStatic(nullptr);
		auto const &Description = *_Operation.m_pDescription;
		co_await fp_WarmStatic(&Description);
		co_await fp_WarmStatic(fg_Find(1));
		co_await fg_WarmStatic(&gc_SelectGroups);
		co_return 0;
	}

	// Must warn: a local, a member of the object, a heap object, a thread's,
	// what a parameter not declared so holds, a pointer member of a static
	// object, what a function whose body can't be seen gives.
	TCFuture<int> f_NotStatic(CDescription const *_pUnknown)
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: TCFuture coroutine 'f_NotStatic' is a member function of act{{.*}}
	{
		CDescription Local{9, "SELECT 9"};
		co_await fp_WarmStatic(&Local);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: '_pDescription' is declared to point to what has static stor{{.*}}
		co_await fp_WarmStatic(&mp_Description);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: '_pDescription' is declared to point to what has static stor{{.*}}
		co_await fp_WarmStatic(new CDescription{10, "SELECT 10"});
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: '_pDescription' is declared to point to what has static stor{{.*}}
		co_await fp_WarmStatic(&gt_Description);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: '_pDescription' is declared to point to what has static stor{{.*}}
		co_await fp_WarmStatic(_pUnknown);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: '_pDescription' is declared to point to what has static stor{{.*}}
		co_await fp_WarmStatic(g_Holder.m_pDescription);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: '_pDescription' is declared to point to what has static stor{{.*}}
		co_await fp_WarmStatic(fg_Opaque());
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: '_pDescription' is declared to point to what has static stor{{.*}}
		co_return 0;
	}

	// A member declared so: assigned, initialized, also in an aggregate and by
	// a designated initializer, and its slot given where it can be set.
	void f_Members(COperationStatic &_Operation)
	{
		CDescription Local{11, "SELECT 11"};
		_Operation.m_pDescription = &gc_SelectGroups;
		_Operation.m_pDescription = &Local;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:31: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
		COperationStatic Aggregate{&Local, 1};
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:30: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
		COperationStatic Designated{.m_pDescription = &Local};
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:49: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
		COperationStatic Clean{&gc_SelectRoles.m_QueryID == nullptr ? nullptr : &gc_SelectUsers, 2};
		// A local pointer to the slot is followed by its uses: none writes through it.
		CDescription const **ppSlot = &_Operation.m_pDescription;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:33: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
		fg_ResetDescription(_Operation.m_pDescription);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but i{{.*}}
		(void)Aggregate;
		(void)Designated;
		(void)Clean;
		(void)ppSlot;
	}

	// Through an actor call: the argument of the member function it runs.
	TCFuture<int> f_ActorCall(CDescription const *_pUnknown)
	{
		co_await mp_Self(&CStaticTransactionActor::fp_WarmStatic, &gc_SelectUsers);
		co_await mp_Self(&CStaticTransactionActor::fp_WarmStatic, _pUnknown);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:61: warning: '_pDescription' is declared to point to what has static stor{{.*}}
		co_return 0;
	}

	CDescription mp_Description{12, "SELECT 12"};
	CCache mp_Cache;
	TCActor<CStaticTransactionActor> mp_Self;
};

// The real code annotated: the field of the operation, the warm function's
// parameter, and the backend's member function the actor call runs.
struct COperationReal
{
	DMibStaticStorage CDescription const *m_pDescription = nullptr;
	int m_Value = 0;
};

template <int t_QueryID>
COperationReal fg_OperationReal(int _Value)
{
	COperationReal Operation;
	Operation.m_pDescription = &gc_OperationDescription<t_QueryID>;
	Operation.m_Value = _Value;
	return Operation;
}

struct CBackendActorReal : CActor
{
	int fp_EnsurePrepared(DMibStaticStorage CDescription const *_pDescription);
};

struct CRealTransactionActorStatic : CActor
{
	TCFuture<CDestroyGuard> f_CheckDestroyedOnResume() const;

	TCFuture<int> fp_WarmPrepared(DMibStaticStorage CDescription const *_pDescription)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		auto Entry = co_await mp_Backend(&CBackendActorReal::fp_EnsurePrepared, _pDescription);
		if (Entry == 0)
			co_return 0;
		if (mp_Cache.f_Contains(_pDescription))
			co_return 0;
		co_await fg_Prepare(_pDescription->m_pSql);
		mp_Cache.f_Insert(_pDescription, Entry);
		co_return 0;
	}

	TCFuture<int> f_Insert(COperationReal _Operation)
	{
		auto CheckDestroy = co_await f_CheckDestroyedOnResume();
		if (_Operation.m_pDescription)
		{
			auto const &Description = *_Operation.m_pDescription;
			co_await fg_Prepare(Description.m_pSql);
			co_await fp_WarmPrepared(&Description).f_Wrap();
		}
		co_return 0;
	}

	static TCFuture<int> fs_Select(CRealTransactionActorStatic *_pTransaction, COperationReal _Operation)
	{
		auto const &Description = *_Operation.m_pDescription;
		co_await fg_Prepare(Description.m_pSql);
		co_await _pTransaction->fp_WarmPrepared(&Description).f_Wrap();
		co_return 0;
	}

	TCActor<CBackendActorReal> mp_Backend;
	CCache mp_Cache;
};

TCFuture<int> fg_UseOperationsReal(TCActor<CRealTransactionActorStatic> _Transaction)
{
	co_return co_await _Transaction(&CRealTransactionActorStatic::f_Insert, fg_OperationReal<5>(1));
}

// A capture of a parameter declared so, in a coroutine lambda, keeps what is
// never gone; of one not declared so, it doesn't.
auto fg_Captures(DMibStaticStorage CDescription const *_pStatic, CDescription const *_pUnknown)
{
	auto fStatic = [&Static = *_pStatic]() -> TCFuture<int>
		{
			co_await fg_Prepare("SELECT");
			co_return Static.m_QueryID;
		}
	;
	auto fUnknown = [&Unknown = *_pUnknown]() -> TCFuture<int>
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:20: warning: a TCFuture coroutine lambda captures 'Unknown' by reference {{.*}}
		{
			co_await fg_Prepare("SELECT");
			co_return Unknown.m_QueryID;
		}
	;
	(void)fStatic;
	return fUnknown;
}

// A pointer loaded from a member of an entry of the actor before a
// suspension: of one declared so, it isn't a lookup into the actor.
struct CEntryStatic
{
	DMibStaticStorage CDescription const *m_pStatic = nullptr;
	CDescription const *m_pUnknown = nullptr;
};

struct CEntriesActor : CActor
{
	TCFuture<int> f_Loaded()
	{
		CDescription const *pStatic = mp_Entries[0].m_pStatic;
		CDescription const *pUnknown = mp_Entries[0].m_pUnknown;
		co_await fg_Prepare("SELECT");
		co_return pStatic->m_QueryID + pUnknown->m_QueryID;
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:34: warning: 'pUnknown' refers into the data of the actor and is used aft{{.*}}
	}

	TCMap<int, CEntryStatic> mp_Entries;
};

// Must warn: a member declared so initialized by a constructor or by its
// default member initializer with what may not be static; clean: with what
// is.
struct CStaticInitialized
{
	CStaticInitialized(CDescription const *_pUnknown)
		: m_pFirst(_pUnknown)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'm_pFirst' is declared to point to what has static storage d{{.*}}
		, m_pSecond(&gc_SelectUsers)
	{
	}

	DMibStaticStorage CDescription const *m_pFirst;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:40: warning: 'm_pFirst' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
	DMibStaticStorage CDescription const *m_pSecond;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:40: warning: 'm_pSecond' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
	DMibStaticStorage CDescription const *m_pDefault = fg_Opaque();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:53: warning: 'm_pDefault' is declared to point to what has static storage{{.*}}
};

// Round 319 audit N3-N6: a declaration only a later one states as static;
// an override declared otherwise than what it overrides; a member set
// through a structured binding or a pointer to it; parenthesized aggregate
// initialization.
struct CStaticLater
{
	void f_Log(CDescription const *_pDescription);
};
void CStaticLater::f_Log(DMibStaticStorage CDescription const *_pDescription)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:64: warning: '_pDescription' is declared to point to what has static stor{{.*}}
{
	(void)_pDescription;
}

struct CStaticBase
{
	DMibStaticStorage virtual CDescription const *f_Get() const;
	virtual void f_Put(DMibStaticStorage CDescription const *_pDescription);
};
struct CStaticDerived : CStaticBase
{
	CDescription const *f_Get() const override;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:22: warning: 'f_Get' isn't declared to give what has static storage durat{{.*}}
	void f_Put(CDescription const *_pDescription) override;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:33: warning: '_pDescription' of 'f_Put' isn't declared to point to what h{{.*}}
};

struct CStaticPair
{
	DMibStaticStorage CDescription const *m_pFirst = nullptr;
	int m_Count = 0;
};

void fg_SetThrough(CStaticPair &_Pair)
{
	CDescription Local{20, "SELECT 20"};
	auto &[pFirst, Count] = _Pair;
	pFirst = &Local;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:11: warning: 'm_pFirst' is declared to point to what has static storage d{{.*}}
	auto pmFirst = &CStaticPair::m_pFirst;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:18: warning: a pointer to 'm_pFirst', a member declared to point to what {{.*}}
	(void)pmFirst;
	CStaticPair Made(&Local, 1);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:19: warning: 'm_pFirst' is declared to point to what has static storage d{{.*}}
	CStaticPair Kept(&gc_SelectUsers, 1);
	(void)Count;
	(void)Made;
	(void)Kept;
}

// Round 320: DMibStaticStorage is for a pointer or a reference to the static
// data; on a reference to a pointer, a view or another value, a catch
// parameter or a union member it is a misuse, reported and credited nowhere.
// The value loaded from an annotated slot of an entry is static; the slot
// isn't.
struct CStaticView
{
	char const *m_pData;
	int m_Length;
};
void fg_Misuse(DMibStaticStorage CDescription const *const &_rpDescription, DMibStaticStorage CStaticView _View);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:61: warning: '_rpDescription' is declared to point to what has static sto{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:107: warning: '_View' is declared to point to what has static storage dura{{.*}}
union UStaticUnion
{
	DMibStaticStorage CDescription const *m_pDescription;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:40: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
	int m_Value;
};
void fg_Catches()
{
	try
	{
	}
	catch (DMibStaticStorage CDescription const *_pDescription)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:47: warning: '_pDescription' is declared to point to what has static stor{{.*}}
	{
		(void)_pDescription;
	}
}

// Round 320 credit, static rows 67-75 (// W must warn, // C clean).
void fg_Accept320(DMibStaticStorage CDescription const *_pDescription);
void fg_AcceptVoid320(DMibStaticStorage void const *_pValue);
thread_local CDescription gt_Description320{30, "SELECT 30"};
struct CStaticRef320
{
	static CDescription const &ms_rDescription;
};
CDescription const &CStaticRef320::ms_rDescription = gt_Description320;
struct CBox320
{
	operator CDescription const *() const { return &gc_SelectUsers; }
};
struct CBase320
{
	virtual CDescription const *f_Get() const { return &gc_SelectUsers; }
};
CDescription const *g_pA320 = nullptr;
CDescription const *g_pB320 = nullptr;
struct CActorCall320 : CActor
{
	void f_Run(DMibStaticStorage CDescription const *_pDescription);
};
template <typename t_CFunction, typename t_CObject, typename ...tp_CArgs>
void fg_Invoke320(t_CFunction _fFunction, t_CObject &_Object, tp_CArgs ...p_Args);

void fg_Static320(bool _bFirst, CStaticRef320 &_Ref, CBase320 &_Base, CBox320 _Box)
{
	CDescription Local{31, "SELECT 31"};
	fg_Accept320(&_Ref.ms_rDescription); // W (a thread's)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: '_pDescription' is declared to point to what has static stor{{.*}}
	g_pA320 = &Local;
	g_pB320 = &Local;
	auto pEither = _bFirst ? g_pA320 : g_pB320;
	fg_Accept320(pEither); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: '_pDescription' is declared to point to what has static stor{{.*}}
	fg_Accept320({}); // C
	fg_AcceptVoid320(&gc_SelectUsers); // C
	// What an unannotated call gives is reported at the boundary, whatever its
	// body (RULES section 0).
	fg_Accept320(_Base.CBase320::f_Get()); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: '_pDescription' is declared to point to what has static stor{{.*}}
	fg_Accept320(_Box); // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:15: warning: '_pDescription' is declared to point to what has static stor{{.*}}
	CActorCall320 Actor;
	fg_Invoke320(&CActorCall320::f_Run, Actor, &Local); // W (round 355): not an actor call, a pointer to a function with a DMibStaticStorage parameter formed
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:16: warning: a pointer to 'f_Run', which has a parameter declared to point to what has static storage duration (DMibStaticStorage){{.*}}
}

// Round 320 declaration rows 78, 79: stated only on a later declaration of a
// variable or a function; a parameter of a pack.
extern CDescription const *g_pLater320;
DMibStaticStorage CDescription const *g_pLater320 = nullptr; // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:39: warning: 'g_pLater320' is declared to point to what has static storag{{.*}}
CDescription const *fg_Later320();
DMibStaticStorage CDescription const *fg_Later320() // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:39: warning: 'fg_Later320' is declared to give what has static storage du{{.*}}
{
	return &gc_SelectUsers;
}
template <typename ...tp_CDescription>
void fg_Pack320(DMibStaticStorage tp_CDescription const *...p_pDescriptions);
void fg_UsePack320()
{
	CDescription Local{32, "SELECT 32"};
	fg_Pack320(&gc_SelectUsers, &Local); // W (the second)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:30: warning: 'p_pDescriptions' is declared to point to what has static st{{.*}}
}
