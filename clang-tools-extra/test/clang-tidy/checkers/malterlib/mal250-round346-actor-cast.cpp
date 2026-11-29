// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 346, stable-members finding 1 (a false report): whether an
// expression designates the actor's object is one helper for the fixed path
// and DMibReturnsPart(Member): `this`, `*this`, the explicit object, and any
// of those through an explicit cast to a base that removes no const (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR346 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; void f_Clear(); }; }
struct CBase
{
	CBase() = default;
	CBase(CBase &&) = delete;
	CBase &operator = (CBase &&) = delete;
	CBase &operator = (CBase const &) = delete;
	DMibReturnsPart(m_V) NR346::TCVector<int> const &f_First() const { return m_V; }
	DMibSetInConstructor NR346::TCVector<int> m_V;
	NR346::TCVector<int> const m_C;
};
struct CApp : CPhaseActor, CBase
{
	TCFuture<int> f_Hold()
	{
		int const *p1 = &static_cast<CBase const &>(*this).m_V[0];
		int const *p2 = &static_cast<CBase const *>(this)->m_V[0];
		int const *p3 = &((CBase const &)*this).m_V[0];
		int const *p4 = &static_cast<CBase const *>(this)->f_First()[0];
		int const *p5 = &static_cast<CBase &>(*this).m_V[0];
		int const *p6 = &this->m_V[0];
		int const *p7 = &static_cast<CBase const &>(*this).m_C[0];
		co_await fg_Suspend();
		co_return *p1 + *p2 + *p3 + *p4 + *p5 + *p6 + *p7; // C (p1 to p5 reported by e2f688c08a3c)
	}
	TCFuture<int> f_Removed() const
	{
		int const *p = &const_cast<CApp *>(this)->m_V[0];
		co_await fg_Suspend();
		co_return *p; // W a cast that removes const
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
};
