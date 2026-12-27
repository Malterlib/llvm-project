// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Pointers that are given each other's values in a loop, and references to what they
// point to: what each holds is every value that reaches it round the loop, whichever is
// asked first (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
bool fg_B();
inline int g_a, g_b;
template <typename T> struct TCBuffer { DMibReturnsPart() T const *f_GetArray() const; };
struct CApp : CPhaseActor
{
	DMibSetInConstructor TCBuffer<int> mp_Fixed;
	TCBuffer<int> mp_Plain;
	TCFuture<int> f_Pointers()
	{
		int const *p1 = mp_Fixed.f_GetArray();
		int const *p2 = mp_Fixed.f_GetArray();
		int const *p3 = mp_Plain.f_GetArray();
		int const *p4 = mp_Fixed.f_GetArray();
		while (fg_B())
		{
			p2 = p3;
			if (fg_B())
			{
				p2 = p1;
				p3 = p4;
			}
			if (fg_B())
			{
				p3 = p2;
				p1 = p3;
			}
		}
		co_await fg_Suspend();
		co_return *p1; // W p3 round the loop
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p1' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_PointersTwin()
	{
		int const *p1 = mp_Fixed.f_GetArray();
		int const *p2 = mp_Fixed.f_GetArray();
		int const *p3 = mp_Fixed.f_GetArray();
		int const *p4 = mp_Fixed.f_GetArray();
		while (fg_B())
		{
			p2 = p3;
			if (fg_B())
			{
				p2 = p1;
				p3 = p4;
			}
			if (fg_B())
			{
				p3 = p2;
				p1 = p3;
			}
		}
		co_await fg_Suspend();
		co_return *p1; // C
	}
	TCFuture<int> f_Static()
	{
		int const *p1 = &g_a;
		int const *p2 = &g_a;
		int const *p3 = mp_Plain.f_GetArray();
		int const *p4 = &g_a;
		while (fg_B())
		{
			p2 = p3;
			if (fg_B())
			{
				p2 = p1;
				p3 = p4;
			}
			if (fg_B())
			{
				p3 = p2;
				p1 = p3;
			}
		}
		co_await fg_Suspend();
		co_return *p1; // W p3 round the loop
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p1' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_StaticTwin()
	{
		int const *p1 = &g_a;
		int const *p2 = &g_a;
		int const *p3 = &g_b;
		int const *p4 = &g_a;
		while (fg_B())
		{
			p2 = p3;
			if (fg_B())
			{
				p2 = p1;
				p3 = p4;
			}
			if (fg_B())
			{
				p3 = p2;
				p1 = p3;
			}
		}
		co_await fg_Suspend();
		co_return *p1; // C
	}
	TCFuture<int> f_Reference()
	{
		int const *p1 = mp_Fixed.f_GetArray();
		int const *p2 = mp_Plain.f_GetArray();
		int const *p3 = mp_Fixed.f_GetArray();
		int const *p4 = nullptr;
		while (fg_B())
		{
			p3 = p2;
			p2 = p4;
			if (fg_B())
				p1 = p3;
			int const &r = *p1;
			p4 = &r;
		}
		co_await fg_Suspend();
		co_return *p4; // W p2 by the reference
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p4' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_ReferenceTwin()
	{
		int const *p1 = mp_Fixed.f_GetArray();
		int const *p2 = mp_Fixed.f_GetArray();
		int const *p3 = mp_Fixed.f_GetArray();
		int const *p4 = nullptr;
		while (fg_B())
		{
			p3 = p2;
			p2 = p4;
			if (fg_B())
				p1 = p3;
			int const &r = *p1;
			p4 = &r;
		}
		co_await fg_Suspend();
		co_return *p4; // C
	}
	TCFuture<int> f_StaticReference()
	{
		int const *p0 = &g_a;
		int const *p1 = mp_Plain.f_GetArray();
		while (fg_B())
		{
			p1 = p1;
			if (fg_B())
				p1 = &g_b;
			int const &r = fg_B() ? *p1 : *p1;
			p1 = &r;
			p0 = p1;
		}
		co_await fg_Suspend();
		co_return *p0; // W p1 by the reference
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p0' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_StaticReferenceTwin()
	{
		int const *p0 = &g_a;
		int const *p1 = &g_b;
		while (fg_B())
		{
			p1 = p1;
			if (fg_B())
				p1 = &g_b;
			int const &r = fg_B() ? *p1 : *p1;
			p1 = &r;
			p0 = p1;
		}
		co_await fg_Suspend();
		co_return *p0; // C
	}
	TCFuture<int> f_OnlyReference()
	{
		int const *p = mp_Fixed.f_GetArray();
		while (fg_B())
		{
			int const &r = *p;
			p = &r;
		}
		co_await fg_Suspend();
		co_return *p; // C by the reference itself
	}
	TCFuture<int> f_OnlyReferencePlain()
	{
		int const *p = mp_Plain.f_GetArray();
		while (fg_B())
		{
			int const &r = *p;
			p = &r;
		}
		co_await fg_Suspend();
		co_return *p; // W its twin
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_Itself()
	{
		int const &r = fg_B() ? r : *mp_Fixed.f_GetArray();
		co_await fg_Suspend();
		co_return r; // W a reference bound to itself designates nothing that can be told
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension
	}
};

// Steps that don't only hand on what they are given. A lookup given a node can give back
// what the node leads to; what it is given is told by every round of the loop. A member, an
// element and a declared part of what never changes don't change either.
struct CNode;
namespace NR
{
	template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; T *m_pData; };
	template <typename T> struct TCMap { T const *f_GetFirst() const; T const *f_FindEqual(T const &_Key) const; T const *f_FindNext(T const *_pKey) const; };
}
struct CNode { int m; CNode const *m_pNext; NR::TCVector<CNode> m_Kids; DMibReturnsPart(m_Kids) CNode const *f_Kid() const; };
struct CNodes : CPhaseActor
{
	DMibSetInConstructor NR::TCMap<CNode> mp_Fixed;
	NR::TCMap<CNode> mp_Plain;
	DMibSetInConstructor TCBuffer<int> mp_Numbers;
	TCBuffer<int> mp_PlainNumbers;
	TCFuture<int> f_Lookup()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = nullptr;
		while (fg_B())
		{
			CNode const &r = *p;
			q = &r;
			p = mp_Fixed.f_FindEqual(r);
		}
		co_await fg_Suspend();
		co_return q->m; // W from the second round on what the lookup gave
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_LookupTwin()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = nullptr;
		while (fg_B())
		{
			CNode const &r = *p;
			q = &r;
			p = mp_Fixed.f_GetFirst();
		}
		co_await fg_Suspend();
		co_return q->m; // C
	}
	TCFuture<int> f_LookupOfNull()
	{
		CNode const *p = nullptr;
		CNode const *q = nullptr;
		while (fg_B())
		{
			q = mp_Fixed.f_FindNext(p);
		}
		co_await fg_Suspend();
		co_return q->m; // C given null, which nothing comes back of
	}
	TCFuture<int> f_LookupFirst()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = mp_Fixed.f_GetFirst();
		while (fg_B())
		{
			if (fg_B())
				p = mp_Fixed.f_FindNext(q);
			else
				p = q;
			CNode const &r = *p;
			q = &r;
		}
		co_await fg_Suspend();
		co_return q->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_LookupLast()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = mp_Fixed.f_GetFirst();
		while (fg_B())
		{
			if (fg_B())
				p = q;
			else
				p = mp_Fixed.f_FindNext(q);
			CNode const &r = *p;
			q = &r;
		}
		co_await fg_Suspend();
		co_return q->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_ChosenFirst()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = mp_Fixed.f_GetFirst();
		while (fg_B())
		{
			p = fg_B() ? mp_Fixed.f_FindNext(q) : q;
			CNode const &r = *p;
			q = &r;
		}
		co_await fg_Suspend();
		co_return q->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_ChosenLast()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = mp_Fixed.f_GetFirst();
		while (fg_B())
		{
			p = fg_B() ? q : mp_Fixed.f_FindNext(q);
			CNode const &r = *p;
			q = &r;
		}
		co_await fg_Suspend();
		co_return q->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_OnlyNullFirst()
	{
		CNode const *p = nullptr;
		CNode const *q = mp_Fixed.f_GetFirst();
		q = p;
		if (fg_B())
			q = p;
		else
			p = q;
		co_await fg_Suspend();
		co_return p->m + q->m; // C null refers to nothing
	}
	TCFuture<int> f_OnlyNullLast()
	{
		CNode const *p = nullptr;
		CNode const *q = mp_Fixed.f_GetFirst();
		q = p;
		if (fg_B())
			p = q;
		else
			q = p;
		co_await fg_Suspend();
		co_return p->m + q->m; // C
	}
	TCFuture<int> f_OnlyNullTwin()
	{
		CNode const *p = mp_Plain.f_GetFirst();
		CNode const *q = mp_Fixed.f_GetFirst();
		q = p;
		if (fg_B())
			q = p;
		else
			p = q;
		co_await fg_Suspend();
		co_return p->m + q->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension
// CHECK-MESSAGES: :[[@LINE-2]]:20: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_KidsFirst()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = p;
		while (fg_B())
		{
			if (fg_B())
				q = &p->m_Kids[0];
			else
				q = p;
			p = q;
		}
		co_await fg_Suspend();
		co_return q->m; // C
	}
	TCFuture<int> f_KidsLast()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = p;
		while (fg_B())
		{
			if (fg_B())
				q = p;
			else
				q = &p->m_Kids[0];
			p = q;
		}
		co_await fg_Suspend();
		co_return q->m; // C
	}
	TCFuture<int> f_Element()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = mp_Fixed.f_GetFirst();
		while (fg_B())
		{
			p = fg_B() ? q : p;
			CNode const &r = p[1];
			q = &r;
		}
		co_await fg_Suspend();
		co_return p->m; // C
	}
	TCFuture<int> f_Part()
	{
		CNode const *p = mp_Fixed.f_GetFirst();
		CNode const *q = p;
		while (fg_B())
		{
			CNode const &r = *p;
			q = &r;
			p = r.f_Kid();
		}
		co_await fg_Suspend();
		co_return q->m; // C
	}
	TCFuture<int> f_KidsFirstPlain()
	{
		CNode const *p = mp_Plain.f_GetFirst();
		CNode const *q = p;
		while (fg_B())
		{
			if (fg_B())
				q = &p->m_Kids[0];
			else
				q = p;
			p = q;
		}
		co_await fg_Suspend();
		co_return q->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_KidsLastPlain()
	{
		CNode const *p = mp_Plain.f_GetFirst();
		CNode const *q = p;
		while (fg_B())
		{
			if (fg_B())
				q = p;
			else
				q = &p->m_Kids[0];
			p = q;
		}
		co_await fg_Suspend();
		co_return q->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_ElementPlain()
	{
		CNode const *p = mp_Plain.f_GetFirst();
		CNode const *q = mp_Plain.f_GetFirst();
		while (fg_B())
		{
			p = fg_B() ? q : p;
			CNode const &r = p[1];
			q = &r;
		}
		co_await fg_Suspend();
		co_return p->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_PartPlain()
	{
		CNode const *p = mp_Plain.f_GetFirst();
		CNode const *q = p;
		while (fg_B())
		{
			CNode const &r = *p;
			q = &r;
			p = r.f_Kid();
		}
		co_await fg_Suspend();
		co_return q->m; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'q' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_SizeOf()
	{
		int const &r = mp_Numbers.f_GetArray()[sizeof(r)];
		int const *p = &r;
		co_await fg_Suspend();
		co_return *p; // C it is only asked for its type
	}
	TCFuture<int> f_NoExcept()
	{
		int const &r = mp_Numbers.f_GetArray()[noexcept(r)];
		int const *p = &r;
		co_await fg_Suspend();
		co_return *p; // C it is only asked for its type
	}
	TCFuture<int> f_SizeOfPlain()
	{
		int const &r = mp_PlainNumbers.f_GetArray()[sizeof(r)];
		int const *p = &r;
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension
	}
	TCFuture<int> f_NoExceptPlain()
	{
		int const &r = mp_PlainNumbers.f_GetArray()[noexcept(r)];
		int const *p = &r;
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension
	}
};
