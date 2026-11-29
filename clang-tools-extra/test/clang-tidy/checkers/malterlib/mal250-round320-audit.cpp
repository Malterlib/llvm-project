// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The audit of the Rust-like verification at round 320 (RULES section 0):
// lines marked // W must warn, // C must stay clean.
#include "malterlib-actor-phase.h"
struct CEntry { int m_Client = 0; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T *f_Get(); T &operator [] (int); };
	template <typename T> struct TCFree { T *f_Pop(); void f_InsertLast(T *_p); };
	template <typename T> struct TCIndex { T &operator [] (int); T &f_Get(int); void f_Insert(T const &); };
}
inline CEntry g_Foreign;
namespace std
{
	template <class T> T &&move(T &_Value);
	template <class T> void swap(T &_Left, T &_Right) { T Temp(std::move(_Left)); _Left = std::move(_Right); _Right = std::move(Temp); }
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:107: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}
TCFuture<int> fg_Suspend();

// A default argument is given to its parameter by the parameter's
// declaration, whatever the function's body does.
inline char const *g_pName = "Name";
DMibStaticStorage inline char const *g_pStatic = "Static";
void fg_Reset(char const *&_rpName = g_pStatic); // W (where the default argument is)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_pStatic' is declared to point to what has static storage {{.*}}
void fg_Read(char const *_pName = g_pStatic);
void fg_Defaults()
{
	fg_Reset(); // C
	fg_Read(); // C
}

// An override of a member function declared to give an entry gives one of
// the same member.
struct CBasePool : CPhaseActor
{
	DMibActorEntriesOf(mp_Pool) virtual CEntry *fp_Pick();
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
};
struct CDerivedPool : CBasePool
{
	CEntry *fp_Pick() override; // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'fp_Pick' isn't declared to give an entry (DMibActorEntriesO{{.*}}
};
struct CDerivedPoolAlike : CBasePool
{
	DMibActorEntriesOf(mp_Pool) CEntry *fp_Pick() override; // C
};

// Swapping a holder whose copy assignment is defaulted out of the class.
struct COutOfLineSwap
{
	DMibSetInConstructor int m_Fixed = 0;
	COutOfLineSwap &operator = (COutOfLineSwap const &_Other);
};
COutOfLineSwap &COutOfLineSwap::operator = (COutOfLineSwap const &_Other) = default;
void fg_SwapOutOfLine(COutOfLineSwap &_Left, COutOfLineSwap &_Right)
{
	std::swap(_Left, _Right); // W (audit of the differential) (restored after the audit of the differential)
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_Fixed' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
}

// The exemption of a constructor ends where it starts a coroutine of its
// object: one of a base, one called through an alias of `this`, one started
// in a member initializer.
struct CCoroutineBase : CActor
{
	TCFuture<int> f_Start();
};
struct CStartsBase : CCoroutineBase
{
	CStartsBase()
	{
		mp_Values.f_Clear(); // C
		(void)f_Start();
		mp_Values.f_Clear(); // C (round 321 rewrite: limits: what a constructor starts is not followed)
	}
	DMibSetInConstructor TCVector<int> mp_Values;
};
struct CStartsThroughAlias : CActor
{
	CStartsThroughAlias()
	{
		auto &Self = *this;
		(void)Self.f_Start();
		mp_Values.f_Clear(); // C (round 321 rewrite: limits: what a constructor starts is not followed)
	}
	TCFuture<int> f_Start();
	DMibSetInConstructor TCVector<int> mp_Values;
};
struct CStartsInInitializer : CActor
{
	CStartsInInitializer()
		: m_Started(f_Start())
	{
		mp_Values.f_Clear(); // C (round 321 rewrite: limits: what a constructor starts is not followed)
	}
	TCFuture<int> f_Start();
	TCFuture<int> m_Started;
	DMibSetInConstructor TCVector<int> mp_Values;
};

// A const operator of a proxy that gives nothing is not valid on the value
// the const twin gives.
struct CWriter
{
	int *m_pValue;
	void operator () (int _Value) const { *m_pValue = _Value; }
	bool operator ~ () const { return !*m_pValue; }
};
struct CWriterBox
{
	CWriter operator [] (int _iIndex);
	bool operator [] (int _iIndex) const;
};
struct CProxyUser : CActor
{
	void f_Write() { mp_Box[0](7); } // W (round 324: a const twin is allowed only on a declared owner) (round 321 rewrite: A5: a const member function of a handle is a read)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	bool f_Read() { return ~mp_Box[0]; } // W (round 324: a const twin is allowed only on a declared owner)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Box' is declared to change only while its object is made{{.*}}
	DMibSetInConstructor CWriterBox mp_Box;
};
