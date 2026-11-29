// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain

// Round 348: the twins of mal250-round345-specializations.cpp, the property of the either/or
// design: with every function declared DMibReturnsPart that has a body the
// walk follows (the declaration-only and the virtual ones are made
// unannotated in both runs), the annotated and the unannotated run give
// identical reports.
// Round 345, keeps-function findings 1 and 2: whether a declaration comes
// from a specialization the user wrote is answered by one helper for every
// annotation and every kind of declaration (fromExplicitSpecialization):
// the declaration itself or anything it was instantiated from is an explicit
// specialization (a class, a partial specialization, a member class, a
// non-template member) or a member template specialized for one
// instantiation of its class. Such a declaration is covered only by its own
// annotation (lines marked // W must warn in one of the checks, // C must
// stay clean in all).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
void fg_Detach(TCFuture<int>);
struct CRun { TCFuture<int> operator () () const; };
// The keeper, its class form: the five shapes.
template <class T> struct DMibKeepsGivenFunction TCBox { template <class F> TCBox(F _f) {} };
template <> struct TCBox<char> { template <class F> TCBox(F _f) {} }; // (1) an explicit specialization
template <class T> struct TCBox<T *> { template <class F> TCBox(F _f) {} }; // (2) a partial specialization
template <> template <class F> TCBox<int>::TCBox(F _f) { fg_Detach(_f()); } // (5) a member template for one instantiation
template <class T> struct TCOuter { struct DMibKeepsGivenFunction CKeeper { template <class F> CKeeper(F _f) {} }; };
template <> struct TCOuter<int>::CKeeper { template <class F> CKeeper(F _f) {} }; // (3) a member class
template <class T> struct DMibKeepsGivenFunction TCPlainBox { TCPlainBox(CRun _f) {} };
template <> TCPlainBox<int>::TCPlainBox(CRun _f) { fg_Detach(_f()); } // (4) a non-template member
DMibKeepsGivenFunction void fg_Primary(CRun _f) { TCBox<long> Box(_f); } // C
DMibKeepsGivenFunction void fg_Explicit(CRun _f) { TCBox<char> Box(_f); } // W
DMibKeepsGivenFunction void fg_Partial(CRun _f) { TCBox<int *> Box(_f); } // W
DMibKeepsGivenFunction void fg_MemberClass(CRun _f) { TCOuter<int>::CKeeper Box(_f); } // W
DMibKeepsGivenFunction void fg_NonTemplate(CRun _f) { TCPlainBox<int> Box(_f); } // W
DMibKeepsGivenFunction void fg_MemberTemplate(CRun _f) { TCBox<int> Box(_f); } // W (not reported by 9a278adf2dd9)
// Its function form: a member template specialized for one instantiation.
template <class T> struct TCHolder
{
	template <class F> DMibKeepsGivenFunction TCFuture<int> f_Keep(F _f) { co_return co_await _f(); }
};
template <> template <class F> TCFuture<int> TCHolder<int>::f_Keep(F _f) { return _f(); } // C not declared so itself (verified as a keeper by 9a278adf2dd9)
void fg_Keepers(int _n)
{
	auto fRun = [_n]() -> TCFuture<int> { co_await fg_Wait(); co_return _n; };
	TCBox<long> Primary(fRun); // C
	TCBox<int> Member(fRun); // W (not reported by 9a278adf2dd9)
	TCHolder<char> Char;
	fg_Detach(Char.f_Keep(fRun)); // C
	TCHolder<int> Int;
	fg_Detach(Int.f_Keep(fRun)); // W (not reported by 9a278adf2dd9)
}
// The other annotations' member template shape.
struct CX { int m_V = 0; };
inline CX g_X;
struct CData { int m_x; };
thread_local CData t_Data;
template <class T> struct TCSource
{
	template <class U> DMibStaticStorage static CX const *fs_Static(U _Value) { return &g_X; }
	template <class U> DMibReturnsThreadLocal static CData *fs_ThreadLocal(U _Value) { return &t_Data; }
	template <class U> static int const &fs_Part(DMibReturnsPart() U const &_Value) { return _Value[0]; }
	template <class U> struct DMibIntrusiveLink TCLink { TCLink *m_pNext = nullptr; };
};
CX g_Other;
template <> template <class U> CX const *TCSource<int>::fs_Static(U _Value) { static CX s_X; return &s_X; }
template <> template <class U> CData *TCSource<int>::fs_ThreadLocal(U _Value) { return &t_Data; }
template <> template <class U> int const &TCSource<int>::fs_Part(U const &_Value) { return _Value[0]; }
template <> template <class U> struct TCSource<int>::TCLink { int *m_pOwned = nullptr; };
TCFuture<int> fg_Static(DMibStaticStorage CX const *_p);
void fg_Statics()
{
	fg_Static(TCSource<char>::fs_Static(1)); // C
	fg_Static(TCSource<int>::fs_Static(1)); // W (not reported by 9a278adf2dd9)
}
DMibReturnsThreadLocal CData *fg_ThreadLocalPrimary() { return TCSource<char>::fs_ThreadLocal(1); } // C
DMibReturnsThreadLocal CData *fg_ThreadLocalMember() { return TCSource<int>::fs_ThreadLocal(1); } // W (not reported by 9a278adf2dd9)
struct CPrimaryLinked { int m_Value = 0; TCSource<char>::TCLink<int> m_Link; };
struct CMemberLinked { int m_Value = 0; TCSource<int>::TCLink<int> m_Link; };
TCFuture<int> fg_PrimaryLink(DMibStaticStorage CPrimaryLinked const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // C
TCFuture<int> fg_MemberLink(DMibStaticStorage CMemberLinked const *_p) { co_await fg_Wait(); co_return _p->m_Value; } // W
namespace NR345 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CApp : CPhaseActor
{
	TCFuture<int> f_Parts()
	{
		int const *p = &TCSource<char>::fs_Part(mp_Fixed);
		int const *q = &TCSource<int>::fs_Part(mp_Fixed);
		co_await fg_Wait();
		co_return *p + *q; // W q (not reported by 9a278adf2dd9), C p
	}
	DMibSetInConstructor NR345::TCVector<int> mp_Fixed;
};
