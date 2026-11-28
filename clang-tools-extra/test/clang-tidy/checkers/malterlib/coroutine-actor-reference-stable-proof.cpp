// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// What never changes is proven step by step: each step that isn't on the
// list (a member held by value, an element of an array, an entry of a
// declared owner by its accessor, a call whose body gives back what its
// arguments are, a cast that keeps the object) ends it, also what can't be
// told. Review round 317 of MAL-250 piece 1.

#include "malterlib-concurrency.h"

namespace std
{
	template <typename t_CValue>
	struct vector
	{
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue *begin();
		t_CValue *end();
		t_CValue const *begin() const;
		t_CValue const *end() const;
		t_CValue const *data() const;
		void clear();
	};

	template <typename t_CFirst, typename t_CSecond>
	struct pair
	{
		t_CFirst first;
		t_CSecond second;
	};

	template <typename t_CKey, typename t_CValue>
	struct map
	{
		using value_type = pair<t_CKey const, t_CValue>;
		t_CValue const &at(t_CKey const &_Key) const;
		t_CKey const &f_FirstKey() const;
		value_type const *f_FirstPair() const;
		t_CValue const *f_Lookup(t_CValue const *_pFallback) const;
		void erase(t_CKey const &_Key);
	};

	template <typename t_CValue>
	struct span
	{
		span(vector<t_CValue> &_Vector);
		t_CValue *begin() const;
		t_CValue *end() const;
		t_CValue *data() const;
	};
}

namespace NProof
{
	template <typename t_CValue>
	struct CEntryOf
	{
		t_CValue m_Value;
	};

	template <typename t_CValue>
	struct TCVector
	{
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue const *begin() const;
		t_CValue const *end() const;
		t_CValue *f_Opaque(t_CValue const *_pValue) const;
		t_CValue const *f_LookupRef(t_CValue const *const &_rpFallback) const;
		CEntryOf<t_CValue> const *f_Other() const;
		t_CValue f_Copy() const;
		struct CIterator
		{
			t_CValue const &operator * () const;
			t_CValue const &operator [] (t_CValue const *_pFallback) const;
			CIterator &operator ++ ();
		};
		CIterator f_GetIterator() const;
		void f_Clear();
	};

	// A collection that only links entries others own: not a declared owner.
	template <typename t_CValue>
	struct TCBorrowingList
	{
		t_CValue *f_GetFirst() const;
		t_CValue const &operator [] (int _Index) const { return m_pValues[_Index]; }
		void f_Remove(t_CValue *_pValue);
		t_CValue *m_pValues = nullptr;
	};

	struct CIterator
	{
		int &operator * () const;
		CIterator &operator ++ ();
		bool operator != (CIterator const &_Other) const;
	};
}

using NProof::TCVector;

TCFuture<int> fg_Suspend();

struct CEntry
{
	int *m_pValue = nullptr;
	int &m_rValue;
	mutable int m_Cache = 0;
	int m_Value = 0;
	NProof::CIterator m_iValue;
};

struct CPlainEntry
{
	int m_Value = 0;
};

struct CStandardLayout
{
	int const m_Anchor = 0;
	TCVector<int> m_Items;
};

// Free helpers whose bodies cross what ends the stable part.
int *fg_PointerOf(TCVector<CEntry> const &_Entries) { return _Entries[0].m_pValue; }
int const *fg_CacheOf(TCVector<CEntry> const &_Entries) { return &_Entries[0].m_Cache; }
int const *fg_ReferredOf(TCVector<CEntry> const &_Entries) { return &_Entries[0].m_rValue; }
int const *fg_FromEntry(CEntry const &_Entry) { return _Entry.m_pValue; }
int const *fg_Pick(TCVector<CEntry> const &_Stable, CEntry _Copy, bool _bFirst)
{
	return _bFirst ? &_Stable[0].m_Value : _Copy.m_pValue;
}
int const *fg_Choose(TCVector<int> const &_Stable, std::span<int> _Other, bool _bFirst)
{
	return _bFirst ? &_Stable[0] : _Other.data();
}
// Of what is given, by reference, only what never changes is given back:
// declared so (DMibReturnsPart), which is what credits it.
int const *fg_First(DMibReturnsPart() TCVector<int> const &_Stable, int const *_pOther) { return &_Stable[0]; }
// A coroutine declared to give a part of what it is given.
TCFuture<int const *> fg_FindIn(DMibReturnsPart() TCVector<int> const &_Values);

int const g_StaticValue = 1;

struct CProofActor : CActor
{
	CProofActor(TCVector<CEntry> _Entries, int &_rValue);

	// What an actor method gives back of an argument is that argument.
	int const *fp_Select(bool _bFirst, int const *_pFallback) const
	{
		return _bFirst ? &mp_Values[0] : _pFallback;
	}

	int const *fp_SelectReturns(bool _bFirst, int const *_pFallback) const
	{
		if (_bFirst)
			return &mp_Values[0];
		return _pFallback;
	}

	TCFuture<int const *> fp_Find()
	{
		co_return &mp_Values[0];
	}

	// Must warn: a free helper gives what a pointer member points to, a
	// mutable member, or what a reference member refers to.
	TCFuture<int> f_FreePointerMember()
	{
		int *pValue = fg_PointerOf(mp_Entries);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_FreeMutableMember()
	{
		int const *pValue = fg_CacheOf(mp_Entries);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_FreeReferenceMember()
	{
		int const *pValue = fg_ReferredOf(mp_Entries);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_FreeFromEntry()
	{
		int const *pValue = fg_FromEntry(mp_Entries[0]);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: a by-value argument that carries a pointer into what can
	// change.
	TCFuture<int> f_FreeByValueBorrow(bool _bFirst)
	{
		int const *pValue = fg_Pick(mp_Entries, mp_Live[0], _bFirst);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_FreeByValueView(bool _bFirst)
	{
		int const *pValue = fg_Choose(mp_Values, std::span<int>(mp_Changing), _bFirst);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: what is given but not given back doesn't count.
	TCFuture<int> f_FreeOtherArgument()
	{
		int const *pValue = fg_First(mp_Values, mp_Changing.data());
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Must warn: an actor method's return of its argument is the argument.
	TCFuture<int> f_MemberFallback(bool _bFirst)
	{
		int const *pValue = fp_Select(_bFirst, mp_Changing.data());
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_MemberFallbackReturns(bool _bFirst)
	{
		int const *pValue = fp_SelectReturns(_bFirst, mp_Changing.data());
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: the argument is what never changes too, but what an actor
	// method gives back isn't followed into its body (VERIFY-GRAMMAR E).
	TCFuture<int> f_MemberFallbackStable(bool _bFirst)
	{
		int const *pValue = fp_Select(_bFirst, &mp_Values[1]);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: what an awaited coroutine of the actor gives isn't followed
	// into its `co_return`s; clean: one declared to give a part of what never
	// changes.
	TCFuture<int> f_Awaited()
	{
		int const *pValue = co_await fp_Find();
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}
	TCFuture<int> f_AwaitedDeclared()
	{
		int const *pValue = co_await fg_FindIn(mp_Values);
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Must warn: a collection that isn't declared to own its entries.
	TCFuture<int> f_BorrowingList()
	{
		int *pValue = mp_Borrowing.f_GetFirst();
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_BorrowingSubscript()
	{
		int const &Value = mp_Borrowing[0];
		co_await fg_Suspend();
		co_return Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Value' refers into the data of the actor and is used after {{.*}}
	}

	// Must warn: a member function of a declared owner, declared to give a
	// pointer to an entry, given a pointer into what can change, which it can
	// give back.
	TCFuture<int> f_OpaqueOfOwner()
	{
		int *pValue = mp_Values.f_Opaque(mp_Changing.begin());
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: the same given what never changes.
	TCFuture<int> f_OpaqueGivenStable()
	{
		int *pValue = mp_Values.f_Opaque(&mp_Values[1]);
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Clean: the same given what has static storage duration, which isn't
	// data of the actor (MAL-250 piece 3).
	TCFuture<int> f_OpaqueGivenStatic()
	{
		int *pValue = mp_Values.f_Opaque(&g_StaticValue);
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Clean: what it is declared to give, an iterator of it, and of a map,
	// its keys, its values and the pairs of them, parts of its nodes.
	TCFuture<int> f_DeclaredIterator()
	{
		auto iValue = mp_Values.f_GetIterator();
		co_await fg_Suspend();
		co_return *iValue;
	}

	TCFuture<int> f_MapParts()
	{
		auto const &Key = mp_Map.f_FirstKey();
		auto const *pPair = mp_Map.f_FirstPair();
		co_await fg_Suspend();
		co_return Key + pPair->first;
	}

	// Must warn: a result of another pointer type isn't an entry of it, and
	// a map's lookup given what can change.
	TCFuture<int> f_OtherPointerType()
	{
		auto const *pOther = mp_Values.f_Other();
		co_await fg_Suspend();
		co_return pOther->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pOther' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_MapGivenChanging()
	{
		CPlainEntry const *pValue = mp_Map.f_Lookup(&mp_ChangingMap.at(1));
		co_await fg_Suspend();
		co_return pValue->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: a copy of an element is a value apart from it.
	TCFuture<int> f_CopyOfElement()
	{
		auto const &Value = mp_Values.f_Copy();
		co_await fg_Suspend();
		co_return Value;
	}

	// Must warn: a view that never changes, whose iterators are at what
	// changes.
	TCFuture<int> f_ConstView()
	{
		int Sum = 0;
		for (int Value : mp_View)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: the loop goes on over the data of the actor after a suspensi{{.*}}
		{
			Sum += Value;
			co_await fg_Suspend();
		}
		co_return Sum;
	}

	// Clean: a loop over a declared owner of the standard library that never
	// changes, and its variable.
	TCFuture<int> f_ConstVectorLoop()
	{
		int Sum = 0;
		for (auto const &Value : mp_Vector)
		{
			co_await fg_Suspend();
			Sum += Value;
		}
		co_return Sum;
	}

	// Clean: an entry accessor of a declared owner of the standard library.
	TCFuture<int> f_ConstMapAt()
	{
		auto const &Value = mp_Map.at(1);
		co_await fg_Suspend();
		co_return Value.m_Value;
	}

	// Must warn: an iterator stored in an entry is at what it was set to.
	TCFuture<int> f_StoredIterator()
	{
		auto iValue = mp_Entries[0].m_iValue;
		co_await fg_Suspend();
		co_return *iValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'iValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: casts that leave the object, load a stored pointer, or take
	// the const away.
	TCFuture<int> f_EnclosingCast()
	{
		int const *pValue = &reinterpret_cast<CStandardLayout const *>(&mp_Layout.m_Anchor)->m_Items[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_StoredPointerCast()
	{
		int const *pValue = reinterpret_cast<int const *const &>(mp_Entries[0]);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_ConstCastAway()
	{
		int const *pValue = &const_cast<TCVector<int> &>(mp_Values)[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCVector<CEntry> const mp_Entries;
	TCVector<CEntry> mp_Live;
	TCVector<int> const mp_Values;
	std::vector<int> mp_Changing;
	NProof::TCBorrowingList<int> const mp_Borrowing;
	std::span<int> const mp_View{mp_Changing};
	std::vector<int> const mp_Vector;
	std::map<int, CPlainEntry> const mp_Map;
	std::map<int, CPlainEntry> mp_ChangingMap;
	CStandardLayout mp_Layout;
};

// Must warn: what never changes of another actor, which can be destroyed
// while this coroutine is suspended without ending it.
struct COtherActor : CActor
{
	TCVector<int> const mp_Values;
};

TCFuture<int> fg_OtherActor(COtherActor *_pOther)
{
	int const *pValue = &_pOther->mp_Values[0];
	co_await fg_Suspend();
	co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
}

struct CThirdActor : CActor
{
	TCFuture<int> f_OtherActor(COtherActor *_pOther)
	{
		int const *pValue = &_pOther->mp_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}
};

// What isn't proven to be owned by a declared owner: a pointer held in an
// entry whatever its class looks like, an iterator a function of a collection
// gives by value, a range that isn't a declared owner however its begin and
// end are found, a handle made from an entry, a bit cast of one, and the
// buffer of a string, which isn't in OwnerTypes.
namespace NNotProven
{
	struct CNode
	{
		TCVector<int> m_Values;
	};

	struct CWrapper
	{
		CWrapper(CWrapper const &_Other) : m_pNode(_Other.m_pNode) {}
		CNode *m_pNode = nullptr;
	};

	struct CCache
	{
		NProof::CIterator m_iBegin;
	};

	struct CIterating
	{
		NProof::CIterator f_GetIterator() const { return {m_pCache->m_iBegin}; }
		CCache *m_pCache = nullptr;
	};

	struct CBorrowedRange
	{
		std::vector<int> *m_pVector = nullptr;
	};
	inline int *begin(CBorrowedRange const &_Range) { return _Range.m_pVector->begin(); }
	inline int *end(CBorrowedRange const &_Range) { return _Range.m_pVector->end(); }

	struct CMutableRange
	{
		int const *begin() const { return m_Values.begin(); }
		int const *end() const { return m_Values.end(); }
		mutable std::vector<int> m_Values;
	};

	struct CHandle
	{
		CEntry const &m_Entry;
		int f_Load() const { return *m_Entry.m_pValue; }
	};

	struct CPointerEntry
	{
		int const *m_pValue;
	};
}

namespace std
{
	template <typename t_CChar>
	struct basic_string
	{
		t_CChar const *data() const;
	};
	using string = basic_string<char>;
}

struct CNotProvenActor : CActor
{
	TCFuture<int> f_NestedPointer()
	{
		int const *pValue = &mp_Wrapper.m_pNode->m_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_IteratorByValue()
	{
		auto iValue = mp_Iterating.f_GetIterator();
		co_await fg_Suspend();
		co_return *iValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'iValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_BorrowedRange()
	{
		int Sum = 0;
		for (int Value : mp_Borrowed)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: the loop goes on over the data of the actor after a suspensi{{.*}}
		{
			Sum += Value;
			co_await fg_Suspend();
		}
		co_return Sum;
	}

	TCFuture<int> f_MutableRange()
	{
		int Sum = 0;
		for (auto Value : mp_Mutable)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: the loop goes on over the data of the actor after a suspensi{{.*}}
		{
			Sum += Value;
			co_await fg_Suspend();
		}
		co_return Sum;
	}

	TCFuture<int> f_Handle()
	{
		NNotProven::CHandle Handle{mp_Entries[0]};
		co_await fg_Suspend();
		co_return Handle.f_Load();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Handle' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_BitCast()
	{
		int const *pValue = __builtin_bit_cast(int const *, mp_Pointers[0]);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: std::basic_string is a declared buffer owner, and `data()` is
	// declared to give a pointer to its element type.
	TCFuture<int> f_StringData()
	{
		char const *pText = mp_Text.data();
		co_await fg_Suspend();
		co_return *pText;
	}

	NNotProven::CWrapper const mp_Wrapper{mp_Wrapper};
	NNotProven::CIterating const mp_Iterating;
	NNotProven::CBorrowedRange const mp_Borrowed;
	NNotProven::CMutableRange const mp_Mutable;
	TCVector<CEntry> const mp_Entries;
	TCVector<NNotProven::CPointerEntry> const mp_Pointers;
	std::string const mp_Text;
};

// Round 318: a slot is apart from the value loaded from it; a call is proven
// by what reaches its returns; an await of a future of FutureTypes only, by a
// `co_return` of the pointer itself; a declared owner of the buffer kind,
// laid out to own it, by accessors no override replaces; a range-for by the
// `begin` and `end` it selects; helpers by their bodies, not their names.
namespace NRound318
{
	struct CSlot
	{
		int *m_pValue = nullptr;
	};

	struct CInline
	{
		int m_Value = 0;
	};

	struct CVirtualEntry
	{
		int m_Value = 0;
	};

	struct CHandle
	{
		operator CEntry const *() const;
		CEntry const *m_pEntry = nullptr;
	};

	template <typename t_CValue>
	struct TCAwaitable
	{
		bool await_ready() const;
		void await_suspend(auto _Handle) const;
		t_CValue await_resume() const;
	};

	struct CHolder
	{
		TCVector<int> const m_Values;
	};

	struct CLinked
	{
		int *m_pValue = nullptr;
	};

	namespace NBad
	{
		inline int *addressof(CLinked const &_Link) { return _Link.m_pValue; }
	}

	// A range whose begin and end are found by their names, declared only.
	struct CNamedRange
	{
		std::vector<int> *m_pValues = nullptr;
	};
	int const *begin(CNamedRange const &_Range);
	int const *end(CNamedRange const &_Range);
}

namespace NProof
{
	// Laid out to hold what it holds in it, not on the heap.
	template <>
	struct TCVector<NRound318::CInline>
	{
		NRound318::CInline const &operator [] (unsigned long _Index) const;
		mutable NRound318::CInline m_Storage[4];
	};

	// An accessor an override can replace.
	template <>
	struct TCVector<NRound318::CVirtualEntry>
	{
		virtual NRound318::CVirtualEntry const &operator [] (unsigned long _Index) const;
	};
}

namespace std
{
	template <typename t_CValue, unsigned long t_nValues>
	struct array
	{
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue m_Values[t_nValues];
	};
}

int *fg_Load(int *const &_rpValue) { return _rpValue; }
int const *fg_Reassigned(int const *_pFirst, int const *_pSecond)
{
	_pFirst = _pSecond;
	return _pFirst;
}

struct CRound318Actor : CActor
{
	// Must warn: a value loaded from a slot that never changes, also through
	// a reference to the slot, or a function given it by reference.
	TCFuture<int> f_LoadedFromSlot()
	{
		auto &rpSlot = mp_Slots[0].m_pValue;
		int *pValue = rpSlot;
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_LoadedByFunction()
	{
		int *pValue = fg_Load(mp_Slots[0].m_pValue);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: the slot itself, kept by reference.
	TCFuture<int> f_Slot()
	{
		int *const &rpSlot = mp_Slots[0].m_pValue;
		co_await fg_Suspend();
		co_return rpSlot ? 1 : 0;
	}

	// Must warn: a parameter the body points elsewhere; a capture a mutable
	// lambda points elsewhere.
	TCFuture<int> f_Reassigned()
	{
		int const *pValue = fg_Reassigned(&mp_Values[0], mp_Changing.data());
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_MutableCapture()
	{
		auto fPick = [pValue = &mp_Values[0], this]() mutable
			{
				pValue = mp_Changing.data();
				return pValue;
			}
		;
		int const *pValue = fPick();
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: what a lambda called in place gives is a boundary, only its
	// captures are followed (VERIFY-GRAMMAR E).
	TCFuture<int> f_LambdaThis()
	{
		int const *pValue = [this] { return &mp_Values[0]; }();
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: a `co_return` converted into the pointer.
	TCFuture<CEntry const *> fp_Converted()
	{
		co_return mp_Handles[0];
	}

	TCFuture<int> f_Converted()
	{
		CEntry const *pEntry = co_await fp_Converted();
		co_await fg_Suspend();
		co_return pEntry->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pEntry' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: a future held in a local and awaited later.
	TCFuture<int const *> fp_Find()
	{
		co_return &mp_Values[0];
	}

	TCFuture<int> f_LocalFuture()
	{
		auto Pending = fp_Find();
		int const *pValue = co_await fg_Move(Pending);
		co_await fg_Suspend();
		co_return *pValue; // W its `co_return`s aren't followed
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}
	TCFuture<int> f_LocalFutureDeclared()
	{
		auto Pending = fg_FindIn(mp_Values);
		int const *pValue = co_await fg_Move(Pending);
		co_await fg_Suspend();
		co_return *pValue; // C declared to give a part of what never changes
	}

	// Must warn: an owner laid out to hold it in it, an accessor an override
	// can replace, a range found by names whose bodies can't be seen, a
	// helper trusted by its name.
	TCFuture<int> f_InlineOwner()
	{
		auto const *pValue = &mp_Inline[0];
		co_await fg_Suspend();
		co_return pValue->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_VirtualAccessor()
	{
		auto const *pValue = &mp_Virtual[0];
		co_await fg_Suspend();
		co_return pValue->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_NamedRange()
	{
		int Sum = 0;
		for (int const &Value : mp_Named)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: the loop goes on over the data of the actor after a suspensi{{.*}}
		{
			co_await fg_Suspend();
			Sum += Value;
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'Value' refers into the data of the actor and is used after {{.*}}
		}
		co_return Sum;
	}

	TCFuture<int> f_NamedHelper()
	{
		int *pValue = NRound318::NBad::addressof(mp_Links[0]);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: an element of a placed fixed array, a braced reference.
	TCFuture<int> f_PlacedArray()
	{
		int const *pValue = &mp_Holders[0].m_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
	}

	TCFuture<int> f_Braced()
	{
		int const &Value{mp_Values[0]};
		co_await fg_Suspend();
		co_return Value;
	}

	// Clean, decided: a pointer loaded from what never changes after the
	// suspension is a fresh load, like a lookup made after it.
	TCFuture<int> f_LoadedAfter()
	{
		CEntry const *pEntry = &mp_Entries[0];
		co_await fg_Suspend();
		co_return *pEntry->m_pValue;
	}

	// Must warn, decided: a static coroutine of the actor isn't its own
	// object's, also given one of its class.
	static TCFuture<int> fs_Run(CRound318Actor *_pThis)
	{
		int const *pValue = &_pThis->mp_Values[0];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCVector<NRound318::CSlot> const mp_Slots;
	TCVector<int> const mp_Values;
	std::vector<int> mp_Changing;
	TCVector<NRound318::CHandle> const mp_Handles;
	TCVector<NRound318::CInline> const mp_Inline;
	TCVector<NRound318::CVirtualEntry> const mp_Virtual;
	NRound318::CNamedRange const mp_Named;
	TCVector<NRound318::CLinked> const mp_Links;
	std::array<NRound318::CHolder, 2> mp_Holders;
	TCVector<CEntry> const mp_Entries;
};

// Round 319: what can make a variable hold something else, told by the
// classifier of its uses; the one binder of arguments; and slot versus value
// at every load.
int const *fg_Rebound(int const *_p, int const *_q, bool _bFirst)
{
	(_bFirst ? _p : _q) = _q;
	return _p;
}

int const *fg_ReboundByAlias(int const *_p, int const *_q)
{
	auto &rp{_p};
	rp = _q;
	return _p;
}

int const *const &fg_SlotOf(int const *_p)
{
	return _p;
}

template <typename t_CValue>
t_CValue const &fg_ConstOf(t_CValue const &_Value)
{
	return _Value;
}

void fg_Replace(TCFuture<int const *> &_Future);

struct CRound319Actor : CActor
{
	TCFuture<int const *> fp_Find()
	{
		co_return &mp_Values[0];
	}

	// Must warn: a parameter made to hold something else through a
	// conditional or an alias; a capture of a mutable lambda.
	TCFuture<int> f_Rebound(bool _bFirst)
	{
		int const *pValue = fg_Rebound(&mp_Values[0], mp_Changing.data(), _bFirst);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_ReboundByAlias()
	{
		int const *pValue = fg_ReboundByAlias(&mp_Values[0], mp_Changing.data());
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_ReboundCapture()
	{
		int const *pValue = [p = &mp_Values[0], q = mp_Changing.data()]() mutable
			{
				(true ? p : q) = q;
				return p;
			}()
		;
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: a future replaced by a function whose body can't be seen gives
	// what can't be told, which isn't taken as a lookup into the actor; it
	// isn't credited by what it was made with either.
	TCFuture<int> f_ReplacedFuture()
	{
		auto Pending = fp_Find();
		fg_Replace(Pending);
		int const *pValue = co_await fg_Move(Pending);
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Must warn: an iterator loaded from a slot through a call that gives a
	// reference; a reference to a parameter's slot, gone when its function
	// returns; a slot cast to be writable; an iterator's subscript given what
	// can change; a fallback by reference to a slot that never changes but
	// holds what can; an argument loaded from a pointer member.
	TCFuture<int> f_IteratorThroughReference()
	{
		auto iValue = fg_ConstOf(mp_Entries[0].m_iValue);
		co_await fg_Suspend();
		co_return *iValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'iValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_ParameterSlot()
	{
		auto &rpValue = fg_SlotOf(&mp_Values[0]);
		co_await fg_Suspend();
		co_return *rpValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'rpValue' refers into the data of the actor and is used afte{{.*}}
	}

	TCFuture<int> f_WritableSlot()
	{
		auto ppValue = &const_cast<int const *&>(mp_Slots[0]);
		co_await fg_Suspend();
		co_return **ppValue;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'ppValue' refers into the data of the actor and is used afte{{.*}}
	}

	TCFuture<int> f_IteratorSubscript()
	{
		auto iValue = mp_Values.f_GetIterator();
		int const *pValue = &iValue[mp_Changing.data()];
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_FallbackSlot()
	{
		int const *pValue = mp_Values.f_LookupRef(mp_Slots[0]);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCFuture<int> f_LoadedArgument()
	{
		int *pValue = mp_Values.f_Opaque(mp_pCached);
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Clean: a future held in a local that nothing replaces.
	TCFuture<int> f_KeptFuture()
	{
		auto Pending = fp_Find();
		int const *pValue = co_await fg_Move(Pending);
		co_await fg_Suspend();
		co_return *pValue; // W its `co_return`s aren't followed
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// Must warn: a coroutine lambda that doesn't capture `this` isn't rooted
	// in the actor, so what a capture is made with isn't credited.
	auto f_MakeDetached()
	{
		return [p = &mp_Values[0]]() -> TCFuture<int>
			{
				co_await fg_Suspend();
				co_return *p;
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
			}
		;
	}

	// Must warn: one that captures `this` made in a member function of the
	// actor and returned, or made in a coroutine of the actor and kept, isn't
	// sure to run on the actor; clean: one awaited where a coroutine of the
	// actor makes it, which ends with it.
	TCFuture<int> f_AwaitedInPlace()
	{
		co_return co_await [this]() -> TCFuture<int>
			{
				int const *pValue = &mp_Values[0];
				co_await fg_Suspend();
				co_return *pValue;
			}()
		;
	}

	TCFuture<int> f_KeptInCoroutine()
	{
		auto Kept = [this]() -> TCFuture<int>
			{
				int const *pValue = &mp_Values[0];
				co_await fg_Suspend();
				co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
			}
		;
		co_return co_await Kept();
	}

	auto f_MakeRooted()
	{
		return [this]() -> TCFuture<int>
			{
				int const *pValue = &mp_Values[0];
				co_await fg_Suspend();
				co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
			}
		;
	}

	TCVector<int> const mp_Values;
	std::vector<int> mp_Changing;
	TCVector<CEntry> const mp_Entries;
	TCVector<int const *> const mp_Slots;
	int const *mp_pCached = nullptr;
};

// P1-3: an iterator parameter whose insides the function overwrites gives
// back what it is made to point to, not what it is given.
struct CRawIterator
{
	int const *m_pValue;
	int const &operator * () const;
	CRawIterator &operator ++ ();
	bool operator != (CRawIterator const &_Other) const;
};

int const *fg_Overwritten(CRawIterator _iValue, int const *_pOther)
{
	_iValue.m_pValue = _pOther;
	return &*_iValue;
}

struct CRawActor : CActor
{
	TCFuture<int> f_Overwritten()
	{
		CRawIterator iStable{&mp_Values[0]};
		int const *pValue = fg_Overwritten(iStable, mp_Changing.data());
		co_await fg_Suspend();
		co_return *pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCVector<int> const mp_Values;
	std::vector<int> mp_Changing;
};

// Round 320 credit, stable rows (// W must warn, // C clean).
void fg_Pick320(int const *&_pValue, std::vector<int> &_Values);
void fg_Pick320(int const *const &_pValue, std::vector<int> &_Values);
struct CQuery320
{
	int m_Fallback = 0;
};
struct CFrozen320
{
	int const *f_Find(CQuery320 const &_Query) const;
	int const *f_Fallback(int const *const &_pSlot) const;
};
template <typename t_CFuture>
struct TCDiscard320
{
	TCDiscard320(t_CFuture &&_Future);
	bool await_ready() const;
	void await_suspend(std::coroutine_handle<> _Handle) const;
	int await_resume() const;
};
namespace NWrap320
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value)
	{
		_Value = t_CType();
		return static_cast<t_CType &&>(_Value);
	}
}
int const *g_pSlot320 = nullptr;
int const *fg_FromQuery320(CQuery320 const &_Query)
{
	return &_Query.m_Fallback;
}

struct CStable320 : CActor
{
	// 01: the overload chosen takes it to be set, whatever its twin does.
	TCFuture<int> f_TwinSet()
	{
		int const *pValue = &mp_Values[0];
		fg_Pick320(pValue, mp_Changing);
		co_await fg_Suspend();
		co_return *pValue; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// 03: made where awaited only through what keeps the future itself.
	TCFuture<int> f_Discarded()
	{
		(void)co_await TCDiscard320<TCFuture<int>>(
			[this]() -> TCFuture<int>
			{
				int const *pValue = &mp_Values[0];
				co_await fg_Suspend();
				co_return *pValue; // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
			}()
		);
		co_return 0;
	}

	TCFuture<int const *> fp_Find()
	{
		co_return &mp_Values[0];
	}

	// 04: a helper named like a move that does more than give it back.
	TCFuture<int> f_WrappedMove()
	{
		auto Pending = fp_Find();
		int const *pValue = co_await NWrap320::fg_Move(Pending);
		co_await fg_Suspend();
		co_return *pValue; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// 07: a subobject of what it is given by reference to const.
	TCFuture<int> f_Subobject()
	{
		int const *pValue = mp_Frozen.f_Find(mp_Queries[0]);
		co_await fg_Suspend();
		co_return *pValue; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	// 08: a static slot given by reference, which holds what can change.
	TCFuture<int> f_StaticSlot()
	{
		g_pSlot320 = mp_Changing.data();
		int const *pValue = mp_Frozen.f_Fallback(g_pSlot320);
		co_await fg_Suspend();
		co_return *pValue; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pValue' refers into the data of the actor and is used after{{.*}}
	}

	TCVector<int> const mp_Values;
	std::vector<int> mp_Changing;
	CFrozen320 const mp_Frozen;
	std::vector<CQuery320> mp_Queries;
};
