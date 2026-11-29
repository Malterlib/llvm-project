// RUN: %check_clang_tidy -check-suffix=REFERENCE -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 344, stable-members finding 1 and thread-local finding 1: what a
// DMibReturnsPart result is, is ONE classification every consumer uses: a
// reference or pointer to the part itself, or into what a part that isn't a
// slot holds or owns, is a place judged as the part is; anything else (a
// result by value, a reference or pointer into what a slot points to) is the
// value the argument holds, judged as a load of the part (lines marked // W
// must warn in one of the checks, // C must stay clean in all).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR344
{
	template <typename T> struct TCVector
	{
		struct CIterator
		{
			T &operator * () const;
			T *operator -> () const;
			CIterator &operator ++ ();
			bool operator != (CIterator const &) const;
			T *m_pData;
		};
		struct CIndexedIterator
		{
			T &operator * () const;
			T *operator -> () const;
			CIndexedIterator &operator ++ ();
			bool operator != (CIndexedIterator const &) const;
			T *m_pData;
			int m_iIndex;
		};
		T &operator [] (int);
		T const &operator [] (int) const;
		CIterator begin();
		CIterator begin() const;
		CIndexedIterator f_Indexed();
		CIndexedIterator f_Indexed() const;
		void f_Clear();
	};
}
using CIt = NR344::TCVector<int>::CIterator;
using CIndexed = NR344::TCVector<int>::CIndexedIterator;
int &fg_Deref(DMibReturnsPart() CIt const &_It) { return *_It; } // C (a misuse by 2d6580b4a66a's types)
int &fg_DerefIndexed(DMibReturnsPart() CIndexed const &_It) { return *_It; } // C (credited as a part by 2d6580b4a66a's types: the index field fooled them)
CIt fg_Copy(DMibReturnsPart() CIt const &_It) { return _It; } // C
int const &fg_Element(DMibReturnsPart() NR344::TCVector<int> const &_Vector) { return _Vector[0]; } // C a place: owned
struct CHolder { CIt m_It; CIndexed m_Indexed; };
int &fg_Spread(DMibReturnsPart() CHolder const &_h) { return fg_Deref(_h.m_It); } // W
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:62: warning: 'fg_Spread' is declared to return a part of what it is given (DMibReturnsPart), but what i{{.*}}
int &fg_SpreadIndexed(DMibReturnsPart() CHolder const &_h) { return fg_DerefIndexed(_h.m_Indexed); } // W (not reported by 2d6580b4a66a): what the member iterator points to isn't a part of _h
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:69: warning: 'fg_SpreadIndexed' is declared to return a part of what it is given (DMibReturnsPart), but{{.*}}
int &fg_SpreadDirect(DMibReturnsPart() CHolder const &_h) { return *_h.m_It; } // W its direct form
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:68: warning: 'fg_SpreadDirect' is declared to return a part of what it is given (DMibReturnsPart), but {{.*}}
CIt fg_Again(DMibReturnsPart() CIt const &_It) { return fg_Copy(_It); } // C the root's value
struct CApp : CPhaseActor
{
	CApp() : m_It(m_Vec.begin()), m_Indexed(m_Vec.f_Indexed()) {}
	TCFuture<int> f_Use()
	{
		int *p = &fg_Deref(m_It);
		int *q = &fg_DerefIndexed(m_Indexed);
		int *r = &*m_It;
		int const *s = &fg_Element(m_Stable);
		co_await fg_Suspend();
		co_return *p + *q + *r + *s; // W p, q (not reported by 2d6580b4a66a): m_Vec can be cleared; C r, a stored iterator's value as before, s an element of what never changes
// CHECK-MESSAGES-REFERENCE: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-REFERENCE: :[[@LINE-2]]:19: warning: 'q' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_Stable()
	{
		CIt It = fg_Copy(m_Stable.begin());
		int const *p = &fg_Deref(m_Stable.begin());
		co_await fg_Suspend();
		co_return *It + *p; // C It; W p (round 347): fg_Deref of an iterator, of class type, gives both readings, and a member of the temporary iterator is gone
// CHECK-MESSAGES-REFERENCE: :[[@LINE-1]]:20: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	void f_Change() { m_Vec.f_Clear(); }
	NR344::TCVector<int> m_Vec;
	DMibSetInConstructor CIt m_It;
	DMibSetInConstructor CIndexed m_Indexed;
	NR344::TCVector<int> const m_Stable;
};
// List D: a copy through a part is a load of the part, as written directly.
struct CData { int m_x; };
struct CDataIt { CData &operator * () const; CData *operator -> () const; };
struct CRef { CData *m_p; };
CDataIt fg_CopyIt(DMibReturnsPart() CDataIt const &_It) { return _It; }
CRef fg_CopyRef(DMibReturnsPart() CRef const &_Ref) { return _Ref; }
thread_local CDataIt t_It;
thread_local CRef t_Ref;
DMibReturnsThreadLocal CDataIt fg_ItPart() { return fg_CopyIt(t_It); } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:53: warning: 'fg_ItPart' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
DMibReturnsThreadLocal CDataIt fg_ItDirect() { return t_It; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:55: warning: 'fg_ItDirect' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
DMibReturnsThreadLocal CRef fg_RefPart() { return fg_CopyRef(t_Ref); } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:51: warning: 'fg_RefPart' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
DMibReturnsThreadLocal CRef fg_RefDirect() { return t_Ref; } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:53: warning: 'fg_RefDirect' is declared to return thread-local data of the thread that calls it (DMibRe{{.*}}
DMibReturnsGivenThreadLocal CDataIt *fg_GivenSlot(int _Thread);
DMibReturnsGivenThreadLocal CDataIt fg_GivenPart(int _Thread) { return fg_CopyIt(*fg_GivenSlot(_Thread)); } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:72: warning: 'fg_GivenPart' is declared to return thread-local data of the thread its arguments name (D{{.*}}
DMibReturnsGivenThreadLocal CDataIt fg_GivenDirect(int _Thread) { return *fg_GivenSlot(_Thread); } // W
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:74: warning: 'fg_GivenDirect' is declared to return thread-local data of the thread its arguments name {{.*}}
