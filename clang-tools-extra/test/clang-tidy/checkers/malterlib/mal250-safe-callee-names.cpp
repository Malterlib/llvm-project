// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-lambda-call,malterlib-coroutine-reference-capture,malterlib-coroutine-unsafe-this %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=SAFE -std=c++20-or-later %s malterlib-coroutine-lambda-call,malterlib-coroutine-reference-capture,malterlib-coroutine-unsafe-this %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', SafeCallees: 'f_WithTransaction;f_WithReadTransaction'}}" -- -I %S/Inputs

// MAL-250 (d), piece 4: DMibKeepsGivenFunction credits the declaration a call
// resolves to, where SafeCallees matched unqualified names (the second run
// lists the two names, whose matching by name this piece doesn't change).
// Before: SafeCallees matches unqualified names. A function that
// suspends, then runs the closure it was given with an argument of its own
// and keeps it alive until its result is done (so DMibRunsGivenFunction,
// which requires it to be run with the caller's arguments, doesn't fit).
// Modeled on CSqlTransaction::f_WithTransaction.

#include "malterlib-concurrency.h"

TCFuture<int> fg_Suspend();

struct CTransaction
{
	TCFuture<int> f_CreateSavepoint();
	CTransaction fp_CopyHandleForScope();

	// Gives the closure to a coroutine that keeps it in its own frame while it
	// runs it through fg_CallSafe.
	template <typename tf_FFunction>
	DMibKeepsGivenFunction TCFuture<int> f_WithTransaction(tf_FFunction _fFunction)
	{
		return fsp_WithTransaction(fp_CopyHandleForScope(), fg_Move(_fFunction));
	}

	template <typename tf_FFunction>
	DMibKeepsGivenFunction static TCFuture<int> fsp_WithTransaction(CTransaction _Transaction, tf_FFunction _fFunction)
	{
		co_await _Transaction.f_CreateSavepoint();
		auto CallbackTransaction = _Transaction.fp_CopyHandleForScope();
		co_return co_await fg_CallSafe(fg_Move(_fFunction), fg_Move(CallbackTransaction));
	}
};

// An unrelated function with the same unqualified name that doesn't keep the
// closure alive: the parameter is destroyed when it returns, while the
// coroutine the closure started is suspended.
struct CUnrelated
{
	template <typename tf_FFunction>
	TCFuture<int> f_WithTransaction(tf_FFunction _fFunction)
	{
		return _fFunction(CTransaction{});
	}
};

struct CApp : CActor
{
	TCFuture<int> f_UseSafe(CTransaction _Transaction, int _Value)
	{
		co_return co_await _Transaction.f_WithTransaction
			(
				[this, _Value](CTransaction _Inner) -> TCFuture<int>
				{
					co_await fg_Suspend();
					co_return _Value + mp_Count;
				}
			)
		;
	}

	TCFuture<int> f_UseUnrelated(CUnrelated _Unrelated, int _Value)
	{
		co_return co_await _Unrelated.f_WithTransaction
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
			(
				[this, _Value](CTransaction _Inner) -> TCFuture<int>
				{
					co_await fg_Suspend();
					co_return _Value + mp_Count;
				}
			)
		;
	}

	// A capture by reference of a local of the caller, which the caller keeps
	// until the awaited result is done.
	TCFuture<int> f_UseSafeByReference(CTransaction _Transaction)
	{
		int Local = 0;
		co_return co_await _Transaction.f_WithTransaction
			(
				[&Local](CTransaction _Inner) -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: a TCFuture coroutine lambda captures 'Local' by reference bu{{.*}}
// CHECK-MESSAGES-SAFE: :[[@LINE-2]]:7: warning: a TCFuture coroutine lambda captures 'Local' by reference bu{{.*}}
				{
					co_await fg_Suspend();
					co_return Local;
				}
			)
		;
	}

	TCFuture<int> f_UseUnrelatedByReference(CUnrelated _Unrelated)
	{
		int Local = 0;
		co_return co_await _Unrelated.f_WithTransaction
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: the closure of a lambda coroutine that uses its captures aft{{.*}}
			(
				[&Local](CTransaction _Inner) -> TCFuture<int>
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: a TCFuture coroutine lambda captures 'Local' by reference bu{{.*}}
// CHECK-MESSAGES-SAFE: :[[@LINE-2]]:7: warning: a TCFuture coroutine lambda captures 'Local' by reference bu{{.*}}
				{
					co_await fg_Suspend();
					co_return Local;
				}
			)
		;
	}

	int mp_Count = 0;
};

// The real code exactly (CSqlDatabaseClient::f_WithTransaction and
// f_WithReadTransaction in Malterlib7 mal-166 0606478, whose options file lists
// both names in SafeCallees): a client that isn't an actor forwards the closure
// to a static coroutine given the backend actor, which runs it through
// fg_CallSafe with a handle of its own; the callers give it closures that
// capture by copy, take the transaction by value and are mutable, from a free
// coroutine given the client by value and from an actor that holds the client.
struct CBackendActor : CActor
{
};

TCFuture<CTransaction> fg_BeginTransaction(TCActor<CBackendActor> _Backend);

struct CDatabaseClient
{
	template <typename tf_FFunction>
	DMibKeepsGivenFunction TCFuture<int> f_WithTransaction(tf_FFunction _fFunction)
	{
		return fsp_WithTransaction(mp_Backend, m_nPipelineLength, fg_Move(_fFunction));
	}

	template <typename tf_FFunction>
	DMibKeepsGivenFunction TCFuture<int> f_WithReadTransaction(tf_FFunction _fFunction)
	{
		return fsp_WithTransaction(mp_Backend, m_nPipelineLength, fg_Move(_fFunction));
	}

	// The backend actor beside the closure can be called too, so the
	// annotation is on the closure's parameter, the one it keeps; only that
	// one is verified (VERIFY-GRAMMAR C).
	template <typename tf_FFunction>
	static TCFuture<int> fsp_WithTransaction(TCActor<CBackendActor> _Backend, unsigned _nPipelineLength, DMibKeepsGivenFunction tf_FFunction _fFunction)
	{
		auto Transaction = co_await fg_BeginTransaction(fg_Move(_Backend)); // C (the actor handle isn't the callable it keeps)
		auto CallbackTransaction = Transaction.fp_CopyHandleForScope();
		auto Result = co_await fg_CallSafe(fg_Move(_fFunction), fg_Move(CallbackTransaction)).f_Wrap();
		co_await Transaction.f_CreateSavepoint();
		co_return Result;
	}

	TCActor<CBackendActor> mp_Backend;
	unsigned m_nPipelineLength = 1;
};

struct CStatement
{
	CStatement(char const *_pSql);
};

TCFuture<int> fg_ExecuteRaw(CTransaction &_Transaction, CStatement _Sql);

TCFuture<int> fg_RawInsideTransaction(CDatabaseClient _Database)
{
	CStatement InsertSql("INSERT");
	CStatement SelectSql("SELECT");

	co_await _Database.f_WithTransaction
		(
			[InsertSql, SelectSql](CTransaction _Transaction) mutable -> TCFuture<int>
			{
				co_await fg_ExecuteRaw(_Transaction, fg_Move(InsertSql));
				co_await fg_ExecuteRaw(_Transaction, fg_Move(SelectSql));

				co_return 0;
			}
		)
	;

	co_return co_await _Database.f_WithReadTransaction
		(
			[SelectSql](CTransaction _Transaction) mutable -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return co_await fg_ExecuteRaw(_Transaction, fg_Move(SelectSql));
			}
		)
	;
}

struct CCatalogActor : CActor
{
	TCFuture<int> f_Persist(int _ProviderID, int _SourceKey)
	{
		auto SourceResult = co_await mp_Database.f_WithTransaction
			(
				[_ProviderID, _SourceKey](CTransaction _Transaction) mutable -> TCFuture<int>
				{
					co_await _Transaction.f_CreateSavepoint();

					co_return _ProviderID + _SourceKey;
				}
			)
			.f_Wrap()
		;
		co_return SourceResult;
	}

	CDatabaseClient mp_Database;
};

// Must warn: functions declared to keep the callable they are given whose
// bodies let it go while what it started still runs: calling it and
// returning its result, giving it to what isn't declared so, or keeping it
// in a member; and an override declared otherwise. Clean: awaiting it by
// value in a coroutine.
// A function object that keeps what it is made with, not declared to keep it.
struct CRunner
{
	template <typename tf_FFunction>
	CRunner(tf_FFunction _fFunction);
	TCFuture<int> operator () (CTransaction _Transaction);
};
TCFuture<int> fg_Unkept(CRunner _fFunction);
struct CDropping
{
	template <typename tf_FFunction>
	DMibKeepsGivenFunction TCFuture<int> f_Called(tf_FFunction _fFunction)
	{
		return _fFunction(CTransaction{});
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Called' is declared to keep the callable it is given (DMi{{.*}}
// CHECK-MESSAGES-SAFE: :[[@LINE-2]]:10: warning: 'f_Called' is declared to keep the callable it is given (DMi{{.*}}
	}

	template <typename tf_FFunction>
	DMibKeepsGivenFunction TCFuture<int> f_GivenOn(tf_FFunction _fFunction)
	{
		return fg_Unkept(fg_Move(_fFunction));
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'f_GivenOn' is declared to keep the callable it is given (DM{{.*}}
// CHECK-MESSAGES-SAFE: :[[@LINE-2]]:20: warning: 'f_GivenOn' is declared to keep the callable it is given (DM{{.*}}
	}

	template <typename tf_FFunction>
	DMibKeepsGivenFunction static TCFuture<int> fs_Awaited(tf_FFunction _fFunction)
	{
		co_return co_await _fFunction(CTransaction{});
	}

	virtual TCFuture<int> f_Virtual(CRunner _fFunction);
};

struct CDroppingDerived : CDropping
{
	DMibKeepsGivenFunction TCFuture<int> f_Virtual(CRunner _fFunction) override;
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'f_Virtual' isn't declared to keep the callable it is given {{.*}}
// CHECK-MESSAGES-SAFE: :[[@LINE-2]]:39: warning: 'f_Virtual' isn't declared to keep the callable it is given {{.*}}
};

struct CDroppingUser : CActor
{
	TCFuture<int> f_Use(int _Value)
	{
		CDropping Dropping;
		auto fRun = [this, _Value](CTransaction _Inner) -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return _Value + mp_Count;
			}
		;
		co_await Dropping.f_Called(fRun);
		co_await Dropping.f_GivenOn(fRun);
		co_return co_await CDropping::fs_Awaited(fRun);
	}

	int mp_Count = 0;
};

// RULES section 0: verified also where the class is declared so (its
// constructors), in members of class templates, and in a member initializer
// only where the member is made with the callable itself (// W must warn,
// // C clean).
struct DMibKeepsGivenFunction CKeepsByClass
{
	CKeepsByClass(CRunner _fFunction)
		: m_fFunction(fg_Move(_fFunction)) // C
	{
	}
	CRunner m_fFunction;
};
struct DMibKeepsGivenFunction CLeaksInInitializer
{
	CLeaksInInitializer(CRunner _fFunction)
		: m_Result(fg_Unkept(fg_Move(_fFunction))) // C (round 321 rewrite: C: the constructors of a class declared so are trusted, not verified)
	{
	}
	TCFuture<int> m_Result;
};
template <typename t_CValue>
struct TCKeeper
{
	DMibKeepsGivenFunction TCFuture<int> f_Run(CRunner _fFunction)
	{
		return fg_Unkept(fg_Move(_fFunction)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'f_Run' is declared to keep the callable it is given (DMibKe{{.*}}
// CHECK-MESSAGES-SAFE: :[[@LINE-2]]:20: warning: 'f_Run' is declared to keep the callable it is given (DMibKe{{.*}}
	}
};
inline TCFuture<int> fg_UseKeeper(TCKeeper<int> &_Keeper, CRunner _fFunction)
{
	return _Keeper.f_Run(fg_Move(_fFunction));
}
