// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CRange'}}" -- -I %S/Inputs
// CRange is declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// Each use of a member declared DMibSetInConstructor, classified by what it is
// in, from every way it is named, and the defaulted operations that replace or
// move from what holds one: verified as const would be. Not followed, as const
// doesn't stop them: a const member, a cast that takes const away, ending or
// making again in place. Review rounds 317 and 318 of MAL-250 piece 1.

#include "malterlib-concurrency.h"

void *operator new(decltype(sizeof(0)) _Size, void *_pWhere) noexcept;

namespace std
{
	template <typename t_CType>
	void destroy_at(t_CType *_pObject);
	template <typename t_CType, typename... tp_CArgs>
	t_CType *construct_at(t_CType *_pObject, tp_CArgs &&..._Args);

	template <typename t_CType>
	struct shared_ptr
	{
		shared_ptr();
		shared_ptr(shared_ptr &&_Other);
		t_CType *m_pObject = nullptr;
	};
}

namespace NFixed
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
		void f_Clear();
	};
}

using NFixed::TCVector;

namespace NFixed
{
	// Iterated by free functions, each with a twin that takes it as const,
	// like Malterlib's TCVector.
	template <typename t_CValue>
	struct TCList
	{
		t_CValue *m_pValues = nullptr;
	};
	template <typename t_CValue>
	t_CValue *begin(TCList<t_CValue> &_List);
	template <typename t_CValue>
	t_CValue *end(TCList<t_CValue> &_List);
	template <typename t_CValue>
	t_CValue const *begin(TCList<t_CValue> const &_List);
	template <typename t_CValue>
	t_CValue const *end(TCList<t_CValue> const &_List);
	template <typename t_CValue>
	t_CValue *fg_First(TCList<t_CValue> &_List);
}

using NFixed::TCList;

void fg_Assign(int *_pValue);
void fg_Assign(int &_Value);
void fg_Read(int const *_pValue);
void fg_SetPointer(int *&_pValue);

struct CBox
{
	mutable int m_Cache = 0;
	int &m_Referred;
	int m_Value = 0;
};

// A holder with the defaulted operations.
struct CDefaultState
{
	DMibSetInConstructor TCVector<int> m_Values;
	int m_Count = 0;
};

// A holder whose operations are its own, which change only the count.
struct COwnState
{
	COwnState();
	COwnState(COwnState &&_Other) : m_Count(_Other.m_Count)
	{
		_Other.m_Count = 0;
	}
	COwnState &operator = (COwnState const &_Other)
	{
		m_Count = _Other.m_Count;
		return *this;
	}
	COwnState &operator = (int _Count)
	{
		m_Count = _Count;
		return *this;
	}

	DMibSetInConstructor TCVector<int> m_Values;
	int m_Count = 0;
};

// A holder with a const member.
struct CConstState
{
	TCVector<int> const m_Values;
};

struct CInner
{
	DMibSetInConstructor int m_Value = 0;
};

struct COuter
{
	COuter(COuter &&_Other)
	{
		*this = fg_Move(_Other);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Value' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	}
	COuter &operator = (COuter &&_Other) = default;

	DMibSetInConstructor CInner m_Inner;
};

struct CBase
{
	DMibSetInConstructor int m_Value = 0;
};

// A constructor of another class, also of a derived one, isn't what makes
// it, in its initializers too.
struct CDerived : CBase
{
	CDerived() : CBase{}, m_Dummy(++m_Value)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_Value' is declared to change only while its object is mad{{.*}}
	{
	}
	int m_Dummy;
};

struct CMaker
{
	CMaker(CBase &_Other) : m_Dummy([&] { return ++_Other.m_Value; }())
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_Value' is declared to change only while its object is mad{{.*}}
	{
	}
	int m_Dummy;
	int m_Init = ++g_pBase->m_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_Value' is declared to change only while its object is mad{{.*}}
	static CBase *g_pBase;
};

// A constructor of its class changes only the object it makes.
struct CPublished
{
	CPublished(CPublished *_pPublished)
	{
		_pPublished->m_Values.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
	}

	DMibSetInConstructor TCVector<int> m_Values;
};

CBase g_Existing;
// An initializer outside a function.
int g_Changed = (g_Existing.m_Value = 3);
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Value' is declared to change only while its object is mad{{.*}}

struct CBound
{
	DMibSetInConstructor int m_Value = 0;
	int m_Count = 0;
};

// Generic code that moves what it is given, like a container moving its
// elements.
template <typename t_CValue>
void fg_MoveEach(t_CValue *_pTo, t_CValue *_pFrom, int _nValues)
{
	for (int iValue = 0; iValue < _nValues; ++iValue)
	{
		_pTo[iValue] = fg_Move(_pFrom[iValue]);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		new (_pTo + iValue) t_CValue(fg_Move(_pFrom[iValue]));
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}
}

CDefaultState fg_MakeDefault();

// Clean: the function's own objects, a local or a parameter by value, a
// temporary, a member or an element of one, replaced or moved from, also built
// as a local and moved into the member where the object is made.
struct CHolderActor : CActor
{
	CHolderActor(CDefaultState _State)
		: mp_Default(fg_Move(_State))
	{
	}

	CHolderActor()
		: mp_Default
		(
			[]
			{
				CDefaultState State;
				State.m_Count = 1;
				return State;
			}()
		)
	{
	}

	CHolderActor(int _Count)
		: mp_Default(fg_MakeDefault())
	{
		CDefaultState Local;
		Local.m_Count = _Count;
		// Must warn: assigning a member in the body replaces it, which the
		// constructor of the actor doesn't make.
		mp_Other = fg_Move(Local);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}

	void f_Own(CDefaultState _Parameter)
	{
		CDefaultState Local;
		Local = fg_MakeDefault();
		CDefaultState Moved(fg_Move(Local));
		CDefaultState FromParameter(fg_Move(_Parameter));
		CDefaultState Locals[2];
		CDefaultState FromElement(fg_Move(Locals[0]));
		struct CPair
		{
			CDefaultState m_State;
		} Pair;
		CDefaultState FromMember(fg_Move(Pair.m_State));
		fg_MoveEach(Locals, Locals + 1, 1);
		fg_MoveEach(&mp_Other, &mp_Default, 1); // C (audit of the differential: reported in the instantiated body of fg_MoveEach) holders that aren't its own handed to generic code (7b, round 324)
	}

	// Through a reference or a pointer, a member, or an element of an array
	// that is one.
	void f_NotOwn(CDefaultState &_State, CDefaultState *_pState)
	{
		CDefaultState FromReference(fg_Move(_State));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		CDefaultState FromPointer(fg_Move(*_pState));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		*_pState = fg_MakeDefault();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		CDefaultState FromMemberElement(fg_Move(mp_Defaults[1]));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		mp_Other = fg_MakeDefault();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}

	CDefaultState mp_Default;
	CDefaultState mp_Other;
	CDefaultState mp_Defaults[2];
};

struct CFixedActor : CActor
{
	CFixedActor()
	{
		// Called where it is made, in either spelling.
		[this] { ++mp_Annotated; }();
		[this] { ++mp_Annotated; }.operator()();
	}

	// Clean, not followed: the const of a const member, or of a const view of
	// an annotated one, cast away, also through a local alias.
	void f_ReferenceAlias()
	{
		auto const &rValue = mp_Const;
		const_cast<int &>(rValue) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what they look up in it across suspensions, bu{{.*}}
		auto const &rAnnotated = mp_Annotated;
		++const_cast<int &>(rAnnotated);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Annotated' is declared to change only while its object is made (DMibSetInConstructor), but is ch{{.*}}
	}

	void f_PointerAlias()
	{
		auto pValue = &mp_Const;
		*const_cast<int *>(pValue) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what they look up in it across suspensions, bu{{.*}}
	}

	// Clean, not followed: a cast that adds const on the way.
	void f_ConstOnTheWay()
	{
		const_cast<int &>(static_cast<int const &>(mp_Const)) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what they look up in it across suspensions, bu{{.*}}
		const_cast<int &>(static_cast<int const &>(mp_Annotated)) = 2;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Annotated' is declared to change only while its object is made (DMibSetInConstructor), but is ch{{.*}}
	}

	// Clean, not followed: a const array's element cast.
	void f_ArrayStep()
	{
		*const_cast<int *>(mp_ConstArray + 1) = 3;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_ConstArray' is const, which coroutines rely on to keep what they look up in it across suspension{{.*}}
	}

	// Through a pointer to the member that isn't const; one of a const member
	// cast isn't followed.
	void f_MemberPointer()
	{
		(this->*&CFixedActor::mp_Annotated) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Annotated' is declared to change only while its object is made (DMibSetInConstructor), but is ch{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:12: warning: a pointer to 'mp_Annotated', a member declared DMibSetInCons{{.*}}
		auto pMember = &CFixedActor::mp_Annotated;
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: a pointer to 'mp_Annotated', a member declared DMibSetInCons{{.*}}
		this->*pMember = 2;
		this->*const_cast<int CFixedActor::*>(&CFixedActor::mp_Const) = 3;
	}

	// Clean, not followed: a const member's cast given to what changes it.
	void f_GivenCast()
	{
		fg_Assign(const_cast<int *>(&mp_Const));
		fg_Assign(const_cast<int &>(mp_Const));
	}

	// Clean: a cast whose result is only read, also through a local pointer,
	// also one pointed elsewhere before it is written through.
	int f_ReadThroughCast()
	{
		auto pValue = const_cast<int *>(&mp_Const);
		fg_Read(const_cast<int *>(&mp_Const));
		return *pValue;
	}

	void f_RepointedBeforeWrite()
	{
		int Local = 0;
		int *pValue = const_cast<int *>(&mp_Const);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what they look up in it across suspensions, bu{{.*}}
		pValue = &Local;
		*pValue = 1;
	}

	void f_ReadThroughGiven()
	{
		auto pValue = const_cast<int *>(&mp_Const);
		fg_Read(pValue);
	}

	// Clean: casts that take no const away from it, of a mutable member and
	// of what a reference member refers to.
	void f_NoConstRemoved()
	{
		const_cast<int &>(mp_Box.m_Cache) = 1;
		const_cast<int &>(mp_Box.m_Referred) = 1;
		++const_cast<CBox &>(mp_Box).m_Referred;
	}

	// Clean: a change that never runs.
	int f_Discarded()
	{
		auto &rValue = const_cast<int &>(mp_Const);
		if constexpr (false)
			rValue = 1;
		auto &rAnnotated = mp_Annotated;
		if constexpr (false)
			++rAnnotated;
		if (false)
			rValue = 1;
		return rValue;
	}

	// Clean, not followed: const members cast to a reference to the pointer.
	void f_PointerSlot(int *_pOther, int const *_pOtherConst)
	{
		const_cast<int *&>(mp_pConst) = _pOther;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_pConst' is const, which coroutines rely on to keep what they look up in it across suspensions, b{{.*}}
		const_cast<int const *&>(mp_pConstToConst) = _pOtherConst;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_pConstToConst' is const, which coroutines rely on to keep what they look up in it across suspens{{.*}}
	}

	// Clean: what the pointer points to, which isn't part of it.
	void f_PointerSlotPointee()
	{
		*const_cast<int *&>(mp_pConst) = 42;
	}

	// Clean: an array that is changed by nothing given as a pointer to const.
	void f_ArrayToConst()
	{
		int const *pValues = mp_AnnotatedArray;
		fg_Read(pValues);
	}

	// A structured binding of it.
	void f_Binding()
	{
		auto &[Value, Count] = mp_Bound;
		Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Value' is declared to change only while its object is mad{{.*}}
	}

	// What initializes a capture runs where the lambda is made.
	void f_CaptureInitializer()
	{
		auto fLater = [Value = (mp_Annotated = 1)] { return Value; };
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Annotated' is declared to change only while its object i{{.*}}
		(void)fLater;
	}

	// By free functions with a const twin of what isn't a declared owner,
	// used only as const: a range-for over it is its begin and end, judged
	// as calls (A6 and A3, round 325).
	int f_FreeTwin()
	{
		int Sum = 0;
		for (auto const &Value : mp_List) // W (round 325)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
			Sum += Value;
		return Sum;
	}

	// By them, written through; by one without a twin.
	void f_FreeTwinWritten()
	{
		for (auto &Value : mp_List)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
			Value = 0;
		*NFixed::fg_First(mp_List) = 0;
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
	}

	// The holder replaced, moved from, ended, or made again in place.
	void f_DefaultHolder(CDefaultState &&_State, CDefaultState (&_States)[2])
	{
		mp_Default = CDefaultState();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		CDefaultState Taken(fg_Move(mp_Default));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		CDefaultState FromParameter(fg_Move(_State));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		CDefaultState FromElement(fg_Move(_States[0]));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}

	// Clean, not followed: ending or making again in place what holds a const
	// member.
	void f_RemadeInPlace()
	{
		mp_ConstState.~CConstState();
		new (&mp_ConstState) CConstState;
		std::destroy_at(&mp_ConstState);
		std::construct_at(&mp_ConstState);
	}

	// Clean: operations of its own, whose bodies are checked where they are,
	// and an owner moved, which doesn't change what it owns.
	void f_OwnHolder(COwnState const &_Other)
	{
		mp_Own = _Other;
		mp_Own = 2;
		COwnState Taken(fg_Move(mp_Own));
		std::shared_ptr<CDefaultState> pMoved(fg_Move(mp_pShared));
	}

	int const mp_Const = 0;
	DMibSetInConstructor int mp_Annotated = 0;
	int const mp_ConstArray[3] = {};
	DMibSetInConstructor int mp_AnnotatedArray[3] = {};
	int *const mp_pConst = nullptr;
	int const *const mp_pConstToConst = nullptr;
	CBox const mp_Box{0, g_Changed};
	CBound mp_Bound;
	CDefaultState mp_Default;
	COwnState mp_Own;
	CConstState mp_ConstState;
	std::shared_ptr<CDefaultState> mp_pShared;
	DMibSetInConstructor TCList<int> mp_List;
};

// Round 318: what const would reject, carried through every step to what it
// is in; the defaulted operations by what they run; the constructor's own
// object only.
namespace NRound318
{
	struct CList
	{
		int &operator [] (int _Index);
		int const &operator [] (int _Index) const;
		void f_Clear();
		void f_Clear() const = delete;
		int &f_Get() &;
		int const &f_Get() const &&;
	};

	// A const operator* declared first, the one that isn't after it.
	struct CIterator
	{
		int const &operator * () const;
		int &operator * ();
		CIterator &operator ++ ();
		void f_Remove();
	};

	struct CRange
	{
		CIterator begin();
		CIterator end();
		CIterator begin() const;
		CIterator end() const;
	};

	struct CBits
	{
		struct CReference
		{
			operator bool () const;
			CReference &operator = (bool _Value);
			unsigned *m_pWord;
		};
		CReference operator [] (int _Index);
		bool operator [] (int _Index) const;
	};

	struct CQuiet
	{
		CQuiet &operator = (CQuiet const &_Other)
		{
			return *this;
		}
		CQuiet &operator = (CQuiet &&_Other)
		{
			return *this;
		}
		DMibSetInConstructor int m_Value = 0;
	};

	struct COuterQuiet
	{
		CQuiet m_Inner;
		int m_Count = 0;
	};

	struct CMovedInt
	{
		DMibSetInConstructor int m_Value = 0;
	};

	struct CMixed
	{
		mutable int m_Cache = 0;
		int &m_External;
	};

	struct CAnonymous
	{
		CAnonymous()
		{
			m_Value = 1;
		}
		struct
		{
			DMibSetInConstructor int m_Value = 0;
		};
	};

	struct CStaticCall
	{
		static void operator () (int &_Value);
	};
}

void fg_Edit(NRound318::CIterator _iValue);
TCFuture<int> fg_Suspend();
int *g_pPublished = nullptr;

struct CRound318 : CActor
{
	CRound318()
	{
		// Clean: through a proven alias of the object it makes.
		auto *pSelf = this;
		pSelf->mp_Value = 1;
		auto &Self = *this;
		Self.mp_Value = 2;
		// Given to what outlives the constructor.
		g_pPublished = &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		// A coroutine lambda after its first suspension runs later.
		auto Later = [this]() -> TCFuture<int>
			{
				auto &rValue = mp_Value;
				co_await fg_Suspend();
				++rValue;
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
				co_return 0;
			}()
		;
		(void)Later;
	}

	CRound318(CRound318 &_Other)
	{
		// Another object, also through a pointer to the member.
		_Other.mp_Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		_Other.*(&CRound318::mp_Value) = 2;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:13: warning: a pointer to 'mp_Value', a member declared DMibSetInConstruc{{.*}}
	}

	~CRound318()
	{
		auto &Self = *this;
		Self.mp_Value = 0;
	}

	// The const twin must be callable: a deleted one, one for an rvalue on an
	// lvalue, aren't; one for an rvalue on one is.
	void f_Twins()
	{
		mp_List.f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
		(void)mp_List.f_Get();
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
		(void)static_cast<NRound318::CList &&>(mp_List).f_Get(); // W (not reported by e07b8e655b6f): M as an xvalue is a change wherever it is (round 332)
	}

	// What a step gives is what it is in in turn.
	void f_PostIncrement()
	{
		auto pValue = mp_Array + 0;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Array' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		*pValue++ = 1;
	}

	void f_AddAssign()
	{
		auto pValue = mp_Array + 0;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Array' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		*(pValue += 1) = 1;
	}

	void f_PreIncrement()
	{
		auto pValue = mp_Array + 0;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Array' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		*++pValue = 1;
	}

	void f_AssignResult()
	{
		auto pAssigned = static_cast<int *>(nullptr);
		*(pAssigned = mp_Array) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Array' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}

	void f_AddressOf()
	{
		*__builtin_addressof(mp_Value) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}

	// An iterator: written through by what isn't const, whatever the order of
	// its operators, given to what takes one, or removing; compared or moved
	// on, read.
	void f_Iterators()
	{
		fg_Edit(mp_Range.begin());
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		mp_Range.begin().f_Remove();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Range' is declared to change only while its object is ma{{.*}}
		auto iValue = mp_Range.begin();
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		++iValue;
		*iValue = 1;
	}

	// Returned by a coroutine, thrown, or kept by a closure given away.
	TCFuture<int *> f_CoReturned()
	{
		co_return &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}

	void f_Thrown()
	{
		throw &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}

	auto f_Closure()
	{
		return [pValue = &mp_Value] { return pValue; };
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}

	auto f_NamedCapture()
	{
		auto pValue = &mp_Value;
		return [pValue] { return pValue; };
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	}

	// Clean: a closure called where it is made, and one held in a local only
	// called, that only read; a copy of the pointer made before it is pointed
	// elsewhere.
	int f_Closures()
	{
		int Other = 0;
		auto pValue = &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		auto fRead = [pValue] { return *pValue; };
		pValue = &Other;
		*pValue = 2;
		return [&] { return mp_Value; }() + fRead();
	}

	// Clean: a value copied into an aggregate, a braced reference only read, a
	// proxy only converted to a value, a call with its callee in parentheses
	// that is const, a structured binding of a mutable and a reference
	// member, an arm a constant condition never chooses.
	int f_Reads(int &_rOther)
	{
		struct CCopy
		{
			int m_Value;
		} Copy{mp_Value};
		auto &rBraced{mp_Value};
		bool bBit = mp_Bits[0];
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_Bits' is declared to change only while its object is mad{{.*}}
		int Value = (mp_List.operator [])(0);
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
		auto &[Cache, External] = mp_Mixed;
		++Cache;
		++External;
		auto &rChosen = false ? mp_Value : _rOther;
		++rChosen;
		return Copy.m_Value + rBraced + bBit + Value;
	}

	// A proxy written through.
	void f_ProxyWritten()
	{
		mp_Bits[0] = true;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Bits' is declared to change only while its object is mad{{.*}}
	}

	// Explicitly declared as what isn't const, also braced.
	void f_Declared()
	{
		int &rValue = mp_Value;
		int &rBraced{mp_Value};
		(void)rValue;
		(void)rBraced;
	}

	// Static operator(): arguments matched to parameters past the object.
	void f_StaticCall()
	{
		NRound318::CStaticCall Call;
		Call(mp_Value);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}

	// Defaulted operations: a member whose own assignment is provided by the
	// user is checked where it is; a moved int is copied.
	void f_Defaulted(NRound318::COuterQuiet const &_Other, NRound318::CMovedInt &_Moved)
	{
		mp_Outer = _Other;
		NRound318::CMovedInt Taken(fg_Move(_Moved));
		(void)Taken;
	}

	// A pointer to the defaulted assignment.
	void f_AssignmentPointer(CDefaultState const &_Other)
	{
		auto pAssign = static_cast<CDefaultState &(CDefaultState::*)(CDefaultState const &)>(&CDefaultState::operator =);
		(mp_State.*pAssign)(_Other);
	}

	DMibSetInConstructor int mp_Value = 0;
	DMibSetInConstructor int mp_Array[4] = {};
	DMibSetInConstructor NRound318::CList mp_List;
	DMibSetInConstructor NRound318::CRange mp_Range;
	DMibSetInConstructor NRound318::CBits mp_Bits;
	DMibSetInConstructor NRound318::CMixed mp_Mixed{0, mp_Value};
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	NRound318::COuterQuiet mp_Outer;
	CDefaultState mp_State;
};

// Round 319: a member function called through a pointer to it; a move by
// co_return; comparisons; a free twin that can't be called; a coroutine lambda
// in a constructor after it can suspend; a view a constructor gives what can
// keep it, also through an explicitly typed alias; a by-value binding.
namespace NRound319
{
	struct CEditable
	{
		void f_Edit();
		int f_Read() const;
		bool operator == (int _Value);
	};
	bool operator < (CEditable &_Left, int _Right);
	bool operator > (CEditable const &_Left, int _Right);

	struct CPair
	{
		CDefaultState m_State;
		int m_Count = 0;
	};

	struct CMovable
	{
		CMovable();
		CMovable(CMovable const &_Other);
		CMovable(CMovable &&_Other);
		~CMovable();
	};
}

void fg_EditValue(int &_Value);
void fg_EditValue(int const &_Value) = delete;
int *g_pSaved = nullptr;
// Declared to keep what it is given (DMibKeepsArgument): at the boundary
// only the declaration decides, not this body (RULES section 0).
void fg_Save(DMibKeepsArgument int *_pValue)
{
	g_pSaved = _pValue;
}
void fg_FillValue(int &_Value);

struct CRound319Fixed : CActor
{
	CRound319Fixed()
	{
		// Given to what can keep it, also through an explicitly typed alias;
		// clean given to what can't be seen, which keeps nothing.
		fg_Save(&mp_Value);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		int *pValue = &mp_Value;
		g_pSaved = pValue;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		fg_FillValue(mp_Value);
		// Clean: an await that can't run doesn't suspend.
		auto Now = [this]() -> TCFuture<int>
			{
				if (false)
					co_await fg_Suspend();
				mp_Value = 2;
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
				co_return 0;
			}()
		;
		(void)Now;
		// After it can suspend, a coroutine lambda called where it is made
		// runs later: also in a loop that suspends.
		auto Later = [this]() -> TCFuture<int>
			{
				for (int iRound = 0; iRound < 2; ++iRound)
				{
					++mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
					co_await fg_Suspend();
				}
				co_return 0;
			}()
		;
		(void)Later;
	}

	void f_MemberPointerCall()
	{
		auto pEdit = &NRound319::CEditable::f_Edit;
		auto pRead = &NRound319::CEditable::f_Read;
		(mp_Editable.*pEdit)();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Editable' is declared to change only while its object is made (DMibSetInConstructor), but is cha{{.*}}
		(void)(mp_Editable.*pRead)();
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_Editable' is declared to change only while its object is made (DMibSetInConstructor), but is cha{{.*}}
	}

	// A move by co_return or return; clean of what is trivially copyable,
	// which a move copies.
	TCFuture<NRound319::CMovable> f_Moved()
	{
		co_return fg_Move(mp_Movable);
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Movable' is declared to change only while its object is {{.*}}
	}

	NRound319::CMovable f_Taken()
	{
		return fg_Move(mp_Movable);
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_Movable' is declared to change only while its object is {{.*}}
	}

	TCFuture<NRound319::CEditable> f_MovedTrivial()
	{
		co_return fg_Move(mp_Editable);
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Editable' is declared to change only while its object is{{.*}}
	}

	// A member comparison that isn't const, a free one given what isn't
	// const; clean given it by reference to const.
	bool f_Compare()
	{
		bool bEqual = mp_Editable == 1;
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Editable' is declared to change only while its object is{{.*}}
		bool bLess = mp_Editable < 1;
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Editable' is declared to change only while its object is{{.*}}
		bool bGreater = mp_Editable > 1;
		return bEqual || bLess || bGreater;
	}

	void f_DeletedTwin()
	{
		fg_EditValue(mp_Value);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}

	// Clean: a structured binding of a copy is the function's own.
	void f_BindingCopy()
	{
		auto [State, Count] = mp_Pair;
		State = CDefaultState();
		(void)Count;
	}

	DMibSetInConstructor int mp_Value = 0;
	DMibSetInConstructor NRound319::CEditable mp_Editable;
	DMibSetInConstructor NRound319::CMovable mp_Movable;
	NRound319::CPair mp_Pair;
};

// Round 319 audit: a pointer through unary plus or a statement expression; a
// pointer stored where a reference is bound; a reference member; a coroutine
// lambda that jumps back; an array moved from; an iterator whose arrow isn't
// const.
int *g_pAudit = nullptr;
struct CAuditRef
{
	CDefaultState &m_rState;
};
struct CArrowIterator
{
	int const &operator * () const;
	int *operator -> () const;
};
struct CAuditArray
{
	CArrowIterator f_Find();
	CArrowIterator f_Find() const;
};

struct CAudit : CActor
{
	CAudit(int *&o_pValue)
	{
		o_pValue = &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		// Clean: stored where a local of the constructor is bound.
		int *pLocal = nullptr;
		auto &rpLocal = pLocal;
		rpLocal = &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		*rpLocal = 1;
		auto Jumped = [&]() -> TCFuture<int>
			{
			Again:
				mp_Value = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
				co_await fg_Suspend();
				if (mp_Value)
					goto Again;
				co_return 0;
			}()
		;
		(void)Jumped;
	}

	void f_Plus()
	{
		*+&mp_Value = 5;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		*({ &mp_Value; }) = 5;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}

	void f_ReferenceAlias()
	{
		auto &rpSlot = g_pAudit;
		rpSlot = &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}

	void f_ReferenceMember()
	{
		CAuditRef Ref{mp_State};
		Ref.m_rState = CDefaultState();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}

	void f_MovedArray()
	{
		auto [First, Second] = fg_Move(mp_aStates);
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		(void)First;
		(void)Second;
	}

	int f_Arrow()
	{
		auto iValue = mp_Array.f_Find();
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_Array' is declared to change only while its object is ma{{.*}}
		return *iValue.operator->() = 1;
	}

	DMibSetInConstructor int mp_Value = 0;
	CDefaultState mp_State;
	CDefaultState mp_aStates[2];
	DMibSetInConstructor CAuditArray mp_Array;
};

// Must warn: a default member initializer that gives its address away, also
// with a constructor defined in the class before the members.
struct CAuditDefault : CActor
{
	CAuditDefault() {}
	DMibSetInConstructor int mp_Value = 0;
	int *mp_pAlias = &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
};

struct CAuditDefaultLater : CActor
{
	DMibSetInConstructor int mp_Value = 0;
	int *mp_pAlias = &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	CAuditDefaultLater();
};

// Audit 10: which operation runs. An inner class whose copy assignment is
// provided but whose move assignment is defaulted is changed by the defaulted
// move of what holds it (must warn); one that can only be copied isn't
// changed by a move from what holds it (clean).
struct CAuditInner
{
	DMibSetInConstructor TCVector<int> m_Values;
	CAuditInner &operator = (CAuditInner const &_Other);
	CAuditInner &operator = (CAuditInner &&_Other) = default;
};
struct CAuditOuter
{
	CAuditInner m_Inner;
};
struct CAuditCopyOnly
{
	DMibSetInConstructor TCVector<int> m_Values;
	CAuditCopyOnly() = default;
	CAuditCopyOnly(CAuditCopyOnly const &_Other);
	CAuditCopyOnly &operator = (CAuditCopyOnly const &_Other);
};
struct CAuditCopyOuter
{
	CAuditCopyOnly m_Inner;
};

struct CAuditOperations : CActor
{
	void f_Replace()
	{
		mp_Outer = CAuditOuter{};
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}

	void f_MoveCopyOnly()
	{
		CAuditCopyOuter Taken(fg_Move(mp_CopyOuter));
		(void)Taken;
	}

	CAuditOuter mp_Outer;
	CAuditCopyOuter mp_CopyOuter;
};

// Round 319 audit N1, N10: an iterator stored through a reference parameter,
// or a local reference bound to a member; a labeled last statement of a
// statement expression.
struct CAuditStores : CActor
{
	void f_Out(NRound318::CIterator &o_iValue)
	{
		o_iValue = mp_Values.begin();
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), but is chang{{.*}}
	}

	void f_Alias()
	{
		auto &riSaved = mp_iSaved;
		riSaved = mp_Values.begin();
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_Values' is declared to change only while its object is made (DMibSetInConstructor), but is chang{{.*}}
	}

	void f_Labeled()
	{
		*({ Last: &mp_Value; }) = 5;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}

	DMibSetInConstructor NRound318::CRange mp_Values;
	NRound318::CIterator mp_iSaved;
	DMibSetInConstructor int mp_Value = 0;
};

// Round 320 (Opus 3): the exemption of a constructor ends where it starts a
// coroutine of the object, or gives `this` to what could: a coroutine that
// reads the member must see it settled. Clean before.
TCFuture<int> fg_Watch(CActor *_pActor);
struct CStartsCoroutine : CActor
{
	CStartsCoroutine()
	{
		mp_Values.f_Clear();
		(void)f_Read();
		mp_Values.f_Clear();
	}

	CStartsCoroutine(int _Value)
	{
		mp_Values.f_Clear();
		(void)fg_Watch(this);
		mp_Values.f_Clear();
	}

	TCFuture<int> f_Read()
	{
		co_await fg_Suspend();
		co_return 0;
	}

	DMibSetInConstructor TCVector<int> mp_Values;
};

// RULES section 0, holder operations (// W must warn, // C clean): the
// operation clang resolved, on the object a pointer designates; defaulted out
// of line is defaulted; copy and move apart; a reference bound to itself.
struct CRuleBase
{
	DMibSetInConstructor TCVector<int> m_Values;
};
struct CRuleDerived : CRuleBase
{
	CRuleDerived &operator = (CRuleDerived const &_Other)
	{
		CRuleBase::operator = (_Other); // W (audit of the differential) (restored after the audit of the differential) (the base's defaulted assignment)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		return *this;
	}
};
struct COutOfLine
{
	DMibSetInConstructor TCVector<int> m_Values;
	COutOfLine &operator = (COutOfLine const &_Other);
};
COutOfLine &COutOfLine::operator = (COutOfLine const &_Other) = default; // W in its own body, as of one that is written (R355)
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'operator=', or given where it {{.*}}
struct CMoveOnlyProvided
{
	DMibSetInConstructor TCVector<int> m_Values;
	CMoveOnlyProvided &operator = (CMoveOnlyProvided const &_Other) = default;
	CMoveOnlyProvided &operator = (CMoveOnlyProvided &&_Other);
};
struct CMoveOuter
{
	CMoveOnlyProvided m_Inner;
};
struct CRuleActor : CActor
{
	void f_Pointer(CRuleBase *_pOther)
	{
		mp_Base.operator = (*_pOther); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		CRuleBase *pBase = &mp_Base;
		pBase->operator = (*_pOther); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}

	void f_OutOfLine(COutOfLine const &_Other)
	{
		mp_OutOfLine = _Other; // C (defaulted out of line)
	}

	void f_Move()
	{
		mp_MoveOuter = CMoveOuter{}; // C (audit of the differential: runs a user-written move assignment, judged in its own body) (round 321 rewrite: VERIFY-GRAMMAR A7: the list does not look into the subobject operation)
	}

	void f_SelfBound()
	{
		CRuleBase &Self = Self;
		Self = CRuleBase{}; // W (audit of the differential) (restored after the audit of the differential) (not proven the function's own)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	}

	CRuleBase mp_Base;
	COutOfLine mp_OutOfLine;
	CMoveOuter mp_MoveOuter;
};
