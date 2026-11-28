// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, stable finding 1: a DMibSetInConstructor member is credited
// only when every class from the object's class down to the class
// declaring it can't be replaced as a whole by a defaulted operation (no
// copy assignment, move assignment or move constructor that is implicit or
// defaulted and not deleted; one clang hasn't declared yet counts as usable)
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NR335
{
	template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; };
	struct CDeleted
	{
		CDeleted() = default;
		CDeleted(CDeleted const &) = delete;
		CDeleted &operator = (CDeleted const &) = delete;
	};
}
// A class between the actor base and the class makes it assignable again.
struct CMid : CActor
{
	CMid() = default;
	CMid(CMid const &) : CActor() {}
	CMid &operator = (CMid const &) { return *this; }
};
struct CThroughMid : CMid
{
	void f_Replace(CThroughMid const &_Other) { *this = _Other; }
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W (not reported by 023bd083b264)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	DMibSetInConstructor NR335::TCVector<int> m_Fixed;
};
// A base deleting its copy operations but with an operator = template, which
// the class's implicit move assignment calls.
struct CTemplateAssign : CActor
{
	CTemplateAssign() = default;
	template <typename T> CTemplateAssign &operator = (T &&_Other);
};
struct CThroughTemplate : CTemplateAssign
{
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W (not reported by 023bd083b264)
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	DMibSetInConstructor NR335::TCVector<int> m_Fixed;
};
// Directly of the test CActor, whose copy operations are deleted.
struct CDirect : CActor
{
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C
	}
	DMibSetInConstructor NR335::TCVector<int> m_Fixed;
};
// Defaulted out of line, not deleted.
struct COutOfLine : CActorInternal
{
	COutOfLine &operator = (COutOfLine const &_Other);
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	DMibSetInConstructor NR335::TCVector<int> m_Fixed;
};
COutOfLine &COutOfLine::operator = (COutOfLine const &_Other) = default;
// A const member deletes the assignments but leaves an implicit move
// constructor, which moves the member out: not credited; the const member
// itself is.
struct CConstMember : CActorInternal
{
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W an implicit move constructor
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	TCFuture<int> f_HoldConst()
	{
		int const *p = &m_Const[0];
		co_await fg_Suspend();
		co_return *p; // C const
	}
	NR335::TCVector<int> const m_Const;
	DMibSetInConstructor NR335::TCVector<int> m_Fixed;
};
// An internal without and with the deleted operations.
struct CInternalPlain : CActorInternal
{
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	DMibSetInConstructor NR335::TCVector<int> m_Fixed;
};
struct CInternalDeleted : NR335::CDeleted
{
	TCFuture<int> f_Hold()
	{
		int const *p = &m_Fixed[0];
		co_await fg_Suspend();
		co_return *p; // C
	}
	DMibSetInConstructor NR335::TCVector<int> m_Fixed;
};
