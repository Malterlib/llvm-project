// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 322: stable-members 2 and 3, static-storage 3 and 4, entries-of 1-4,
// and DMibReturnsPart's lambda and declaration rules (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"

namespace NR322
{
	// A view: its elements aren't held by containment.
	struct CView { int *begin() const; int *end() const; int *m_pData; int m_Length; };
	// A buffer on the heap, a declared owner; one laid out with an inline
	// array, which isn't.
	template <typename t_CValue> struct TCVector
	{
		t_CValue &operator [] (int);
		t_CValue const &operator [] (int) const;
		t_CValue *begin();
		t_CValue *end();
		t_CValue const *begin() const;
		t_CValue const *end() const;
		t_CValue *m_pData;
	};
	template <typename t_CValue> struct TCInlineVector
	{
		t_CValue &operator [] (int);
		t_CValue const &operator [] (int) const;
		t_CValue m_Inline[4];
	};
	// Iterated by free functions, as Malterlib's TCVector is.
	template <typename t_CValue> struct TCFreeIterated
	{
		t_CValue &operator [] (int);
		t_CValue const &operator [] (int) const;
		t_CValue *m_pData;
	};
	template <typename t_CValue> t_CValue *begin(TCFreeIterated<t_CValue> &_Container);
	template <typename t_CValue> t_CValue *end(TCFreeIterated<t_CValue> &_Container);
	template <typename t_CValue> struct TCAnnotatedIterated
	{
		t_CValue &operator [] (int);
		t_CValue const &operator [] (int) const;
		t_CValue *m_pData;
	};
	template <typename t_CValue> t_CValue *begin(DMibReturnsPart() TCAnnotatedIterated<t_CValue> &_Container);
	template <typename t_CValue> t_CValue *end(DMibReturnsPart() TCAnnotatedIterated<t_CValue> &_Container);
	template <typename T> struct TCBox { T &operator * (); };
	template <typename T> struct TCLinkedList
	{
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		T &f_InsertLast();
		T *f_FindEqual(int);
		TCBox<T> f_Copy(int) const;
		CIterator begin();
		CIterator end();
	};
}
struct CHolder { NR322::CView m_View; int m_Array[2]; };

// Stable 2: E's range-for only over a part that holds its elements by containment.
int const *fg_FromView(DMibReturnsPart() CHolder const &_Holder)
{
	for (int const &Value : _Holder.m_View)
		return &Value; // W a view's elements aren't a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'fg_FromView' is declared to return a part of what it is giv{{.*}}
	return nullptr;
}
int const *fg_FromArray(DMibReturnsPart() CHolder const &_Holder)
{
	for (int const &Value : _Holder.m_Array)
		return &Value; // C
	return nullptr;
}
// Stable 3: one definition of a declared owner.
int &fg_FromOwner(DMibReturnsPart() NR322::TCVector<int> &_Values) { return _Values[0]; } // C
int &fg_FromInline(DMibReturnsPart() NR322::TCInlineVector<int> &_Values) { return _Values[0]; } // W not a declared owner by its layout
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'fg_FromInline' is declared to return a part of what it is giv{{.*}}

// Static 3: what a DMibReturnsPart callee gives is never static storage.
struct CDescription { int m_Id = 0; };
struct CStaticHolder
{
	DMibReturnsPart() CDescription &f_Get() { return m_Map[0]; }
	NR322::TCVector<CDescription> m_Map;
};
inline CStaticHolder g_Holder;
void fg_NeedRef(DMibStaticStorage CDescription const &_r);
void fg_Static3()
{
	fg_NeedRef(g_Holder.f_Get()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: '_r' is declared to refer to what has static storage duratio{{.*}}
}

// Static 4: a string literal or a static array through an actor call.
inline char const gc_Text[] = "Static";
inline CDescription g_Array[2];
struct CApp : CActor
{
	int f_Text(DMibStaticStorage char const *_pText);
	int f_Desc(DMibStaticStorage CDescription const *_pDescription);
};
void fg_Static4(TCActor<CApp> _Actor)
{
	_Actor(&CApp::f_Text, "Literal"); // C
	_Actor(&CApp::f_Text, gc_Text); // C
	_Actor(&CApp::f_Desc, g_Array); // C
}

struct CEntry { int m_Value = 0; CEntry *m_pChildren[2]; };
inline CEntry g_Foreign;
CEntry *fg_Next(DMibReturnsPart() NR322::TCLinkedList<CEntry> &_Pool) { return _Pool.f_FindEqual(0) + 1; } // C a part, verified by E
struct CEntries : CPhaseActor
{
	// Entries 1: a generic lambda's instantiated body is verified.
	void f_Generic()
	{
		[this](auto _p) { m_pCurrent = _p; }(&g_Foreign); // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		[this](auto _v) { m_Fixed = _v; }(1); // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
		fp_Template(&g_Foreign);
	}
	template <typename T> void fp_Template(T _p)
	{
		m_pCurrent = _p; // W a member template's instantiation (the control)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	}
	void f_Parts()
	{
		// Entries 2: a part isn't an entry.
		m_pCurrent = fg_Next(mp_Pool); // W (and given by a non-const reference, the phase rule of mp_Pool)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:24: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Next', whose parameter '_Pool', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		// Entries 3: an iterator is the owner's iterator type.
		m_pCurrent = &*mp_Pool.f_Copy(0); // W a pointer into a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
		for (CEntry &Entry : mp_Pool)
			m_pCurrent = &Entry; // C its own begin and end
	}
	// Entries 4: a range-for over Member by the begin and end it selects.
	void f_FreeRanges()
	{
		for (CEntry &Entry : mp_Free)
			m_pFree = &Entry; // W free begin and end not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_pFree' is declared to point to an entry of 'mp_Free' (DMi{{.*}}
		for (CEntry &Entry : mp_Annotated)
			m_pAnnotated = &Entry; // C free begin and end declared DMibReturnsPart on the container
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_pAnnotated' is declared to point to an entry of 'mp_Annotated' (DMibActorEntriesOf), but what is {{.*}}
	}
	DMibActorEntries(Destroy) NR322::TCLinkedList<CEntry> mp_Pool;
	DMibActorEntries(Destroy) NR322::TCFreeIterated<CEntry> mp_Free;
	DMibActorEntries(Destroy) NR322::TCAnnotatedIterated<CEntry> mp_Annotated;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	DMibActorEntriesOf(mp_Free) CEntry *m_pFree = nullptr;
	DMibActorEntriesOf(mp_Annotated) CEntry *m_pAnnotated = nullptr;
	DMibSetInConstructor int m_Fixed = 0;
};

// DMibReturnsPart on a lambda's call operator is a misuse (its object is the closure); on its parameter it is a
// declaration like any function's, the body verified against it; a parameter declared so only later.
void fg_Lambda()
{
	auto fGet = [](DMibReturnsPart() CHolder &_Holder) -> int * { return &_Holder.m_Array[0]; }; // C
	auto fOther = [](DMibReturnsPart() CHolder const &_Holder) -> int const * { for (int const &Value : _Holder.m_View) return &Value; return nullptr; }; // W a view's elements aren't a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'operator()' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	auto fObject = [] DMibReturnsPart() (CHolder &_Holder) -> int * { return &_Holder.m_Array[0]; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a lambda is declared to return a part of the object it is called on (DMibReturnsPart), which on a lambda is a misuse{{.*}}
	(void)fGet; (void)fOther; (void)fObject;
}
int *fg_LaterPart(CHolder &_Holder);
int *fg_LaterPart(DMibReturnsPart() CHolder &_Holder) { return &_Holder.m_Array[0]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'fg_LaterPart' or one of its parameters is declared to return {{.*}}
