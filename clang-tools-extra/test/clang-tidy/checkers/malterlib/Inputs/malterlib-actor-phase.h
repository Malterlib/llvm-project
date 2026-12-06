#pragma once

#include "malterlib-concurrency.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

// The annotations of Mib/Core/TidyAnnotations.
#define DMibActorEntries(...) [[clang::annotate("malterlib-actor-entries", #__VA_ARGS__)]]
#ifdef MAL250_ANNOTATIONS_OFF
#define DMibActorEntriesOf(d_Member)
#else
#define DMibActorEntriesOf(d_Member) [[clang::annotate("malterlib-actor-entries-of", #d_Member)]]
#endif
#define DMibActorEntryCleared(d_Member) [[clang::annotate("malterlib-actor-entry-cleared", #d_Member)]]
#define DMibActorPhase(...) [[clang::annotate("malterlib-actor-phase", #__VA_ARGS__)]]
#define DMibActorPhaseEntry(...) [[clang::annotate("malterlib-actor-phase-entry", #__VA_ARGS__)]]
#define DMibActorPhaseFlag(...) [[clang::annotate("malterlib-actor-phase-flag", #__VA_ARGS__)]]
#define DMibActorPhaseGuard(...) [[clang::annotate("malterlib-actor-phase-guard", #__VA_ARGS__)]]
// A non-const member function of a collection that removes no entry of its object and gives no non-const view of it
// away (a provisional name).
#define DMibRemovesNoEntries [[clang::annotate("malterlib-removes-no-entries")]]

namespace NMib::NContainer
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		// As Malterlib_Container_Map.h declares them.
		using CKey = t_CKey;
		using CValue = t_CValue;

		struct CIterator
		{
			explicit operator bool () const;
			t_CValue &operator * () const;
			t_CValue *operator -> () const;
			CIterator &operator ++ ();
			void f_Remove();
			CIterator f_GetIterator() const;
			void f_Next();
			void f_Prev();
		};

		t_CValue &operator [] (t_CKey const &_Key);
		t_CKey *f_FindSmallestKey();
		t_CKey const *f_FindSmallestKey() const;
		t_CValue *f_FindEqual(t_CKey const &_Key) { return fg_ModelResult<t_CValue *>(*this); }
		t_CValue const *f_FindEqual(t_CKey const &_Key) const;
		bool f_Remove(t_CKey const &_Key);
		// Takes the key by a forwarding reference, like TCMap.
		template <typename tf_CKey>
		bool f_RemoveKey(tf_CKey &&_Key);
		void f_Clear();
		bool f_TryRemovePointerBasedComparison(t_CValue *_pValue);
		template <typename tf_CStream>
		void f_Consume(tf_CStream &_Stream);
		CIterator f_GetIterator();
		CIterator f_GetIterator(t_CKey const &_Key);
		t_CValue *begin();
		t_CValue *end();
		t_CValue const *begin() const;
		t_CValue const *end() const;

		// The views of Malterlib_Container_Map.h: each holds the map by
		// reference and makes iterators of it, which can remove.
		struct CEntries
		{
			CEntries(TCMap &_Map) : mp_Map(_Map) {}
			CIterator f_GetIterator() { return mp_Map.f_GetIterator(); }

		protected:
			TCMap &mp_Map;
		};
		struct CKeys
		{
			CKeys(TCMap &_Map) : mp_Map(_Map) {}
			CIterator f_GetIterator() { return mp_Map.f_GetIterator(); }

		protected:
			TCMap &mp_Map;
		};
		struct CEntriesConst
		{
			CEntriesConst(TCMap const &_Map) : mp_Map(_Map) {}

		private:
			TCMap const &mp_Map;
		};
		CEntries f_Entries() & { return *this; }
		CEntriesConst f_Entries() const & { return *this; }
		CKeys f_Keys() & { return *this; }
	};

	// A container a loop goes over through free functions, like Malterlib's.
	template <typename t_CValue>
	struct TCFreeList
	{
		t_CValue *f_GetFirst() { return fg_ModelResult<t_CValue *>(*this); }
		void f_Clear();
	};

	template <typename tf_CContainer>
	auto begin(tf_CContainer &&_Container) -> decltype(_Container.f_GetFirst());
	template <typename tf_CContainer>
	auto end(tf_CContainer &&_Container) -> decltype(_Container.f_GetFirst());

	template <typename t_CValue>
	struct TCLinkedList
	{
		// As Malterlib_Container_LinkedList.h declares its iterator: another
		// iterator at the same place from a const member function.
		struct CIterator
		{
			CIterator f_GetIterator() const;
			void f_Next();
			void f_Remove();
			t_CValue *f_GetCurrent() const;
			operator t_CValue * () const;
			t_CValue *operator -> () const;
			void operator ++ ();
		};

		t_CValue *f_GetFirst() { return fg_ModelResult<t_CValue *>(*this); }
		void f_Clear();
		CIterator f_GetIterator();
	};

	template <typename t_CValue>
	struct TCVector
	{
		t_CValue &operator [] (int _Index);
		t_CValue &f_Insert(t_CValue const &_Value) { return fg_ModelResult<t_CValue &>(*this); }
		void f_Clear();
	};

	// Iterated as Malterlib_Core_Misc.h iterates TCVector: a free begin / end
	// that give a pointer into its data.
	template <typename tf_CType>
	tf_CType *begin(DMibReturnsPart() TCVector<tf_CType> &_Container);
	template <typename tf_CType>
	tf_CType const *begin(DMibReturnsPart() TCVector<tf_CType> const &_Container);
	template <typename tf_CType>
	tf_CType *end(DMibReturnsPart() TCVector<tf_CType> &_Container);
	template <typename tf_CType>
	tf_CType const *end(DMibReturnsPart() TCVector<tf_CType> const &_Container);
}

namespace NMib::NStr
{
	struct CStr
	{
		CStr();
		CStr(char const *);
		bool operator < (CStr const &) const;
	};
}

namespace NMib::NCryptography
{
	template <typename t_CContainer>
	NStr::CStr fg_RandomID(t_CContainer &_Container);
	template <typename t_CContainer>
	NStr::CStr fg_FastRandomID(t_CContainer &_Container);
}

namespace NMib::NConcurrency
{
	struct CExceptionPointer
	{
		CExceptionPointer();
		CExceptionPointer(decltype(nullptr));
	};

	CExceptionPointer fg_MakeError(char const *_pMessage);

	// A result that, once set, ends the coroutine like an error does.
	template <typename t_CType>
	struct TCAsyncResult
	{
		using CValue = t_CType;

		void f_SetResult(t_CType _Value);
		void f_SetResult(TCAsyncResult const &_Other);
		void f_SetException(CExceptionPointer _pException);
		void f_Clear();
	};

	// An error converted to the pointer, like `DMibErrorInstance(...)` gives.
	struct CException
	{
		CException(char const *_pType, char const *_pMessage);
		operator CExceptionPointer() const;
	};

	// Ends the coroutine on resume once the guarded phase began, while it lives.
	struct COnResumeScope
	{
		~COnResumeScope();
	};

	// The callback gives an exception pointer, or a result with a value type,
	// like the real one requires.
	template <typename t_CResult>
	concept COnResumeResult = requires { typename t_CResult::CValue; };

	template <typename t_FFunction>
		requires requires (t_FFunction &_fFunction)
		{
			requires COnResumeResult<decltype(_fFunction())> || __is_same(decltype(_fFunction()), CExceptionPointer);
		}
	TCFuture<COnResumeScope> fg_OnResume(t_FFunction &&_fFunction)
	{
		return {};
	}

	struct CPhaseActor : CActor
	{
		// As Malterlib's actors: never copied or moved.
		CPhaseActor() = default;
		CPhaseActor(CPhaseActor &&_Other) = delete;
		CPhaseActor(CPhaseActor const &_Other) = delete;
		CPhaseActor &operator = (CPhaseActor &&_Other) = delete;
		CPhaseActor &operator = (CPhaseActor const &_Other) = delete;

		DMibActorPhaseFlag(Destroy) bool f_IsDestroyed() const;
		DMibActorPhaseGuard(Destroy) TCFuture<COnResumeScope> f_CheckDestroyedOnResume() const;

		DMibActorPhase(Destroy) virtual TCFuture<int> fp_Destroy();
		DMibActorPhaseEntry(Destroy) TCFuture<int> fp_DestroyInternal()
		{
			co_await fp_Destroy();
			co_return 0;
		}
	};

	struct CDistributedAppActor : CPhaseActor
	{
		struct CState
		{
			DMibActorPhaseFlag(StopApp) bool m_bStoppingApp = false;
		};

		DMibActorPhaseGuard(Destroy, StopApp) TCFuture<COnResumeScope> fp_CheckStoppedOrDestroyedOnResume() const;

		DMibActorPhase(StopApp) virtual TCFuture<int> fp_StopApp();
		DMibActorPhaseEntry(StopApp) TCFuture<int> f_StopApp()
		{
			mp_State.m_bStoppingApp = true;
			co_await fp_StopApp();
			co_return 0;
		}

		CState mp_State;
	};
}

using namespace NMib::NContainer;
using namespace NMib::NStr;
using namespace NMib::NCryptography;
