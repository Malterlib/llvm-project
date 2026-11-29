// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain

// Round 348: the twins of mal250-round344-part-kind.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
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
int &fg_SpreadIndexed(DMibReturnsPart() CHolder const &_h) { return fg_DerefIndexed(_h.m_Indexed); } // W (not reported by 2d6580b4a66a): what the member iterator points to isn't a part of _h
int &fg_SpreadDirect(DMibReturnsPart() CHolder const &_h) { return *_h.m_It; } // W its direct form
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
	}
	TCFuture<int> f_Stable()
	{
		CIt It = fg_Copy(m_Stable.begin());
		int const *p = &fg_Deref(m_Stable.begin());
		co_await fg_Suspend();
		co_return *It + *p; // C It; W p (round 347): fg_Deref of an iterator, of class type, gives both readings, and a member of the temporary iterator is gone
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
DMibReturnsThreadLocal CDataIt fg_ItDirect() { return t_It; } // W
DMibReturnsThreadLocal CRef fg_RefPart() { return fg_CopyRef(t_Ref); } // W (not reported by 2d6580b4a66a)
DMibReturnsThreadLocal CRef fg_RefDirect() { return t_Ref; } // W
DMibReturnsGivenThreadLocal CDataIt *fg_GivenSlot(int _Thread);
DMibReturnsGivenThreadLocal CDataIt fg_GivenPart(int _Thread) { return fg_CopyIt(*fg_GivenSlot(_Thread)); } // W (not reported by 2d6580b4a66a)
DMibReturnsGivenThreadLocal CDataIt fg_GivenDirect(int _Thread) { return *fg_GivenSlot(_Thread); } // W
