// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, false reports: an explicit move of a root parameter in list E
// is its value; a non-coroutine function returning a future and declared
// DMibStaticStorage may return a call of a function declared alike; a
// reference extending a pointer temporary forms an object path (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
namespace std { template <typename T> T &&move(T &_Value); }
struct CIter { int &operator * () const; CIter &operator ++ (); bool operator == (CIter const &) const; };
int const *fg_PtrMove(DMibReturnsPart() int const *_p) { return std::move(_p); } // C (reported by 2548c50cbdb0)
int const *fg_PtrPlain(DMibReturnsPart() int const *_p) { return _p; }
CIter fg_IterMove(DMibReturnsPart() CIter _It) { return std::move(_It); } // C (reported by 2548c50cbdb0)
CIter fg_IterPlain(DMibReturnsPart() CIter _It) { return _It; }
int const &fg_RefMove(DMibReturnsPart() int const &_r) { return std::move(_r); }

TCFuture<int> fg_Wait();
struct CDesc { int m_Value = 0; };
inline CDesc g_Desc;
DMibStaticStorage TCFuture<CDesc const *> fg_Coroutine()
{
	co_return &g_Desc; // C
}
DMibStaticStorage TCFuture<CDesc const *> fg_Plain()
{
	return fg_Coroutine(); // C (reported by 2548c50cbdb0) a call of a function annotated alike
}
DMibStaticStorage CDesc const *fg_PlainPtr();
DMibStaticStorage CDesc const *fg_PlainPtr2()
{
	return fg_PlainPtr(); // C
}
TCFuture<int> fg_User()
{
	CDesc const *p = co_await fg_Plain();
	co_await fg_Wait();
	co_return p->m_Value;
}
inline int const g_aValues[4] = {1, 2, 3, 4};
TCFuture<int> fg_Array(DMibStaticStorage int const (&_aValues)[4]) // C
{
	co_await fg_Wait();
	co_return _aValues[0];
}
TCFuture<int> fg_ArrayUser()
{
	co_return co_await fg_Array(g_aValues);
}

struct CEntry { int m_Value = 0; };
namespace NB { template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst() { return fg_ModelResult<T *>(*this); } }; }
struct CState
{
	CState() = default;
	CState(CState const &) = delete;
	CState &operator = (CState const &) = delete;
	DMibActorEntries(Destroy) NB::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
};
struct CApp : CPhaseActor
{
	void f_Extended()
	{
		CState *const &rp = &mp_State;
		rp->m_pCurrent = rp->mp_Pool.f_GetFirst(); // C (reported by 2548c50cbdb0) a pointer local
		CState *p = &mp_State;
		p->m_pCurrent = p->mp_Pool.f_GetFirst(); // C
	}
	CState mp_State;
};
