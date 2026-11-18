// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Each use of a member that never changes after its object is made, const
// itself or declared DMibSetInConstructor, classified by what it is in, from
// every way it is named, and the operations that replace, move from, end or
// make again what holds one. Review round 317 of MAL-250 piece 1.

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
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Inner' is declared to change only while its object is mad{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:3: warning: 'm_Value' is declared to change only while its object is mad{{.*}}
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
		new (_pTo + iValue) t_CValue(fg_Move(_pFrom[iValue]));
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
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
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
		fg_MoveEach(&mp_Other, &mp_Default, 1);
	}

	// Through a reference or a pointer, a member, or an element of an array
	// that is one.
	void f_NotOwn(CDefaultState &_State, CDefaultState *_pState)
	{
		CDefaultState FromReference(fg_Move(_State));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
		CDefaultState FromPointer(fg_Move(*_pState));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
		*_pState = fg_MakeDefault();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
		CDefaultState FromMemberElement(fg_Move(mp_Defaults[1]));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
		mp_Other = fg_MakeDefault();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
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

	// Through a local alias of the member, before the cast.
	void f_ReferenceAlias()
	{
		auto const &rValue = mp_Const;
		const_cast<int &>(rValue) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what t{{.*}}
		auto const &rAnnotated = mp_Annotated;
		++const_cast<int &>(rAnnotated);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Annotated' is declared to change only while its object i{{.*}}
	}

	void f_PointerAlias()
	{
		auto pValue = &mp_Const;
		*const_cast<int *>(pValue) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what t{{.*}}
	}

	// A cast that adds const on the way.
	void f_ConstOnTheWay()
	{
		const_cast<int &>(static_cast<int const &>(mp_Const)) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what t{{.*}}
		const_cast<int &>(static_cast<int const &>(mp_Annotated)) = 2;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Annotated' is declared to change only while its object i{{.*}}
	}

	void f_ArrayStep()
	{
		*const_cast<int *>(mp_ConstArray + 1) = 3;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_ConstArray' is const, which coroutines rely on to keep w{{.*}}
	}

	// Through a pointer to the member.
	void f_MemberPointer()
	{
		(this->*&CFixedActor::mp_Annotated) = 1;
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to 'mp_Annotated', a member declared DMibSetInCons{{.*}}
		auto pMember = &CFixedActor::mp_Annotated;
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: a pointer to 'mp_Annotated', a member declared DMibSetInCons{{.*}}
		this->*pMember = 2;
		this->*const_cast<int CFixedActor::*>(&CFixedActor::mp_Const) = 3;
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to 'mp_Const', a const member, is taken here and i{{.*}}
	}

	// The cast given to what changes it.
	void f_GivenCast()
	{
		fg_Assign(const_cast<int *>(&mp_Const));
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what t{{.*}}
		fg_Assign(const_cast<int &>(mp_Const));
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Const' is const, which coroutines rely on to keep what t{{.*}}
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

	// Through a cast to a reference to a pointer: the pointer itself.
	void f_PointerSlot(int *_pOther, int const *_pOtherConst)
	{
		const_cast<int *&>(mp_pConst) = _pOther;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_pConst' is const, which coroutines rely on to keep what {{.*}}
		const_cast<int const *&>(mp_pConstToConst) = _pOtherConst;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_pConstToConst' is const, which coroutines rely on to kee{{.*}}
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

	// Clean: by free functions with a const twin, used only as const.
	int f_FreeTwin()
	{
		int Sum = 0;
		for (auto const &Value : mp_List)
			Sum += Value;
		return Sum;
	}

	// By them, written through; by one without a twin.
	void f_FreeTwinWritten()
	{
		for (auto &Value : mp_List)
			Value = 0;
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
		*NFixed::fg_First(mp_List) = 0;
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
	}

	// The holder replaced, moved from, ended, or made again in place.
	void f_DefaultHolder(CDefaultState &&_State, CDefaultState (&_States)[2])
	{
		mp_Default = CDefaultState();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
		CDefaultState Taken(fg_Move(mp_Default));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
		CDefaultState FromParameter(fg_Move(_State));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
		CDefaultState FromElement(fg_Move(_States[0]));
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Values' is declared to change only while its object is ma{{.*}}
	}

	void f_RemadeInPlace()
	{
		mp_ConstState.~CConstState();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is const, which coroutines rely on to keep what t{{.*}}
		new (&mp_ConstState) CConstState;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is const, which coroutines rely on to keep what t{{.*}}
		std::destroy_at(&mp_ConstState);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is const, which coroutines rely on to keep what t{{.*}}
		std::construct_at(&mp_ConstState);
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Values' is const, which coroutines rely on to keep what t{{.*}}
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
