// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', NodeStableContainers: 'CBox;CRange'}}" -- -I %S/Inputs
// CBox, CRange are declared a node-stable container: a const twin is allowed only on a declared owner (round 324).

// VERIFY-GRAMMAR A, DMibSetInConstructor: one case for each line of the list
// (accepted, marked C) and one for each "otherwise" family (reported,
// marked W). Each use of the member is reported once, at its first change.
#include "malterlib-actor-phase.h"

TCFuture<int> fg_Suspend();
namespace NMib
{
	template <typename t_CType> void fg_Swap(t_CType &_Left, t_CType &_Right);
}
void fg_ReadRef(int const &);
void fg_ReadPtr(int const *);
void fg_ByValue(int);
void fg_Write(int &);
void fg_WritePtr(int *);
void fg_Twin(int &);
void fg_Twin(int const &);
int *g_pKept;
int &fg_Kept();
struct CHandle;
void fg_ReadHandle(CHandle);

struct CBox
{
	int m_Data = 0;
	mutable int m_Cache = 0;
	int &m_rOther;
	int f_Get() const;
	int &f_Ref();
	int const &f_Ref() const;
	int *f_Ptr();
	int const *f_Ptr() const;
	void f_Set(int);
	void f_Moved() &&;
};

struct CHandle
{
	int &operator * () const;
	int *operator -> () const;
	CHandle &operator ++ ();
	bool operator == (CHandle const &) const;
	int f_Peek() const;
	void f_Step();
	int *m_pRaw;
};

struct CRange
{
	CHandle begin();
	CHandle begin() const;
	CHandle end();
	CHandle end() const;
};

struct CHeld
{
	CHeld() = default;
	CHeld(CHeld const &_Other)
	{
		*this = _Other; // C A7 acting on `this` in its constructor
	}
	CHeld &operator = (CHeld const &) = default;
	DMibSetInConstructor int m_Fixed = 0;
};

struct CNonTrivial
{
	CNonTrivial();
	CNonTrivial(CNonTrivial const &);
	CNonTrivial(CNonTrivial &&);
};
struct CMoveHeld
{
	DMibSetInConstructor CNonTrivial m_Values;
};

struct CA : CActor
{
	CA(int &o_Value)
	{
		// The exemption: the whole body, on `this`, also given away.
		mp_Value = 1;                // C
		g_pKept = &mp_Value;         // W (round 348): a non-const view that leaves the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		[this] { mp_Value = 2; }();  // C (an in-place lambda that isn't a coroutine counts as here)
		mp_Held = CHeld{};           // W (audit of the differential) (restored after the audit of the differential) (a member's own class's member, not this class's)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		(void)f_Start();
		mp_Value = 3;                // C (round 321 V25-V35: what a constructor starts or gives `this` to isn't followed, a limit)
		[this]() -> TCFuture<int>
		{
			mp_Value = 4; // W (a coroutine lambda doesn't count as the constructor)
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
			co_return 0;
		}();
	}
	CA(CA const &) = default;
	CA &operator = (CA const &) = default;
	CA(CA &, int) : mp_Value(1), mp_pAlias(&mp_Value) {} // W (round 348): stored in a member by a member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	~CA() { mp_Value = 0; } // C

	TCFuture<int> f_Start();

	int f_Reads()
	{
		int Copy = mp_Value;           // C A1 read
		(void)sizeof(mp_Value);        // C A1 unevaluated
		mp_Value;                      // C A1 discarded
		fg_ReadRef(mp_Value);          // C A2 reference to const
		fg_ReadPtr(&mp_Value);         // C A2 pointer to const
		fg_ByValue(mp_Value);          // C A2 by value
		int const &r = mp_Value;       // C A2 bound to const
		(void)mp_Box.f_Get();          // C A3 const
		(void)mp_Box.m_Cache;          // C A3 a mutable member isn't part of it
		return Copy + r + mp_Box.f_Ref(); // C A3 non-const with a const twin, read
	}

	void f_Twins()
	{
		mp_Box.f_Ref() = 1;    // W A3 its result is a view of it
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
		*mp_Box.f_Ptr() = 1;   // W A3
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
		fg_Twin(mp_Value);     // W A4 a free function with a const twin, but not of a declared owner (round 324)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		fg_Write(mp_Value);    // W A4 without one
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		mp_Box.f_Set(1);       // W A3 non-const without a twin
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
		static_cast<CBox &&>(mp_Box).f_Moved(); // W A3 &&-qualified on an rvalue of it
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	}

	void f_Views()
	{
		auto &r = mp_Value;    // C A5 a view in a tracked local
		int Read = r;          // C
		r = Read;              // W A5 written through the view
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		int *p = &mp_Array[0]; // C
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Array' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		p = p + 1;             // C A5 arithmetic
		(void)(p == nullptr);  // C A5 comparison
		*p = 2;                // W A5 *p gives it
		auto i = mp_Range.begin(); // C A5 a handle
		++i;                   // C
		(void)i.f_Peek();      // C A5 const member function
		(void)*i;              // C
		*i = 1;                // W A5 *h gives it
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Range' is declared to change only while its object is ma{{.*}}
	}

	void f_HandleStep()
	{
		auto i = mp_Range.begin();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		i.f_Step();            // W A5 another member function of the handle
	}

	void f_Loops()
	{
		for (int Value : mp_Array) // C A6 by value
			(void)Value;
		for (int const &Value : mp_Array) // C A6 by reference to const
			(void)Value;
		for (int &Value : mp_Array)
			Value = 0; // W A6 by non-const reference, a view
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Array' is declared to change only while its object is ma{{.*}}
	}

	void f_Escapes(int *&o_pValue)
	{
		mp_Value = 1;            // W write
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		++mp_Value;              // W write
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		g_pKept = &mp_Value;     // W into a global
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		o_pValue = &mp_Value;    // W out-parameter
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		mp_pAlias = &mp_Value;   // W into a member
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		fg_WritePtr(&mp_Value);  // W a pointer to what isn't const
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
		auto f = [&r = mp_Value] { return r; }; // W a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		(void)f;
		int CA::*pMember = &CA::mp_Value; // W a pointer to member
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a pointer to 'mp_Value', a member declared DMibSetInConstruc{{.*}}
		(void)pMember;
	}

	int &f_Return() { return mp_Value; } // W return as non-const
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	int const &f_ReturnConst() { return mp_Value; } // C
	void f_Throw() { throw &mp_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}

	void f_PointerViews()
	{
		int *p = &mp_Value;
		fg_ReadPtr(p);             // C A2 a pointer view given to a parameter of pointer to const
		fg_ReadPtr(&mp_Array[1]);  // C A2
		fg_ReadPtr(p + 1);         // C A2 stepped, still to const there
	}

	void f_PointerViewWritten()
	{
		int *p = &mp_Value;
		fg_WritePtr(p);            // W a non-const pointer view
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}

	void f_HandleGiven()
	{
		auto i = mp_Range.begin();
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'mp_Range' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		fg_ReadHandle(i);          // W a handle given by value to a parameter that could write through it
	}

	void f_Untracked()
	{
		int *p = &mp_Value;
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
		int **pp = &p; // W the place that makes the local untracked
		(void)pp;
	}

	void f_Holders(CHeld &_Other, CHeld const &_Source, CMoveHeld &_Moved)
	{
		_Other = _Source; // W (audit of the differential) (restored after the audit of the differential) A7 a defaulted copy assignment
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		CMoveHeld Taken(static_cast<CMoveHeld &&>(_Moved)); // W (audit of the differential) (restored after the audit of the differential) A7 a defaulted move of what isn't trivially copyable
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
		(void)Taken;
		NMib::fg_Swap(_Other, mp_Held); // W (audit of the differential) (restored after the audit of the differential) A7 a swap
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
		CHeld Own;
		Own = _Source; // C A7 the function's own object
	}

	DMibSetInConstructor int mp_Value = 0;
	DMibSetInConstructor int mp_Array[4] = {};
	DMibSetInConstructor CBox mp_Box{0, 0, mp_Value};
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_Box' is declared to change only while its object is made (DMibSetInConstructor), but is changed {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'mp_Value' is declared to change only while its object is made (DMibSetInConstructor), but is change{{.*}}
	DMibSetInConstructor CRange mp_Range;
	CHeld mp_Held;
	int *mp_pAlias = nullptr;
};

// Templates: verified in what clang instantiated, never as written; in an
// instantiation `this` isn't dependent, so the member bodies of a class
// template are verified like any other.
template <typename T>
struct TCA : CActor
{
	void f_Change(T _Value)
	{
		mp_Value = _Value; // W in its instantiation
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Value' is declared to change only while its object is ma{{.*}}
	}
	void f_NeverCalled()
	{
		mp_Value = 2; // C never instantiated
	}
	DMibSetInConstructor T mp_Value = 0;
};

// A7 in generic code, decided on the instantiation: exempt only when the
// holder's type is a parameter of the function's own template (or of a class
// template it is a member of) substituted.
template <typename T> void fg_AssignGeneric(T &_To, T const &_From)
{
	_To = _From; // W (audit of the differential) generic code: the holder's type is the function's parameter
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}
template <typename T> struct TCMoveAll
{
	static void fs_Move(T &_To, T &_From)
	{
		_To = static_cast<T &&>(_From); // W (audit of the differential) generic code: a parameter of the class template it is a member of
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	}
};
template <typename T> struct TCPair { T m_First; int m_Second; };
template <typename T> void fg_AssignFirst(TCPair<T> &_Pair, T const &_From)
{
	_Pair.m_First = _From; // W (audit of the differential) generic code: the holder's type is a template argument of the specialization, decided by types (round 324)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}
void fg_AssignPlainFirst(TCPair<CHeld> &_Pair, CHeld const &_From)
{
	_Pair.m_First = _From; // W (audit of the differential) (restored after the audit of the differential) a template's member used in plain code isn't generic code
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}

void fg_InstantiateA(TCA<int> &_A, CHeld &_To, CHeld &_From, TCPair<CHeld> &_Pair)
{
	_A.f_Change(1);
	fg_AssignGeneric(_To, _From); // C (audit of the differential: reported in the instantiated body) a holder handed to generic code (7b, round 324)
	TCMoveAll<CHeld>::fs_Move(_To, _From); // C (audit of the differential: reported in the instantiated body) both, as above
	fg_AssignFirst(_Pair, _From); // C (audit of the differential: reported in the instantiated body) as above
}
