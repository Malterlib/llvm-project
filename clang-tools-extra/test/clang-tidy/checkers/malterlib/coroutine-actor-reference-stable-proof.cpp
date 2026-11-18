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
		CEntryOf<t_CValue> const *f_Other() const;
		t_CValue f_Copy() const;
		struct CIterator
		{
			t_CValue const &operator * () const;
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
// Of what is given, by reference, only what never changes is given back.
int const *fg_First(TCVector<int> const &_Stable, int const *_pOther) { return &_Stable[0]; }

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

	// Clean: the argument is what never changes too.
	TCFuture<int> f_MemberFallbackStable(bool _bFirst)
	{
		int const *pValue = fp_Select(_bFirst, &mp_Values[1]);
		co_await fg_Suspend();
		co_return *pValue;
	}

	// Clean: a stable lookup that an awaited coroutine of the actor gives.
	TCFuture<int> f_Awaited()
	{
		int const *pValue = co_await fp_Find();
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
