// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// What a function whose body can't be seen gives back of what it is given by a
// pointer, by value or in a reference to a pointer, as of what it is given by
// reference: a lookup into the data of the actor, or a lookup in the data or
// the object it is given the address of (lines marked // W must warn, // C
// must stay clean). Not where its declaration says it gives back none of it
// (DMibReturnsNew, DMibNotGivenBack, DMibReturnsPart on another parameter),
// nor a pointer whose value is static.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"

TCFuture<int> fg_Suspend();
struct CEntry { int m_Value = 0; };
struct CTexts
{
	DMibStaticStorage char const *m_pStatic = nullptr;
	char const *m_pPlain = nullptr;
};
struct CApp;
using CPlainMap = TCMap<int, CEntry>;
CEntry g_Entry;

CEntry *fg_IdPtr(CEntry *_p);
CEntry *fg_IdConstPtr(CEntry *const _p);
CEntry const *fg_IdPtrToConst(CEntry const *_p);
CEntry *fg_IdPtrRef(CEntry *const &_p);
CEntry &fg_IdRef(CEntry &_r);
int const *fg_IdIntPtr(int const *_p);
char const *fg_IdText(char const *_p);
CEntry *fg_FindP(CPlainMap *_pMap, int _Key);
CEntry *fg_FindPC(CPlainMap const *_pMap, int _Key);
CEntry *fg_ThisP(CApp *_pThis, int _Key);
struct CHelper
{
	static CEntry *fs_FindP(CPlainMap *_pMap, int _Key);
};
inline CEntry *fg_OtherVis(CEntry *_p) { return &g_Entry; }
DMibReturnsNew CEntry *fg_IdNew(CEntry *_p);
CEntry *fg_IdNotGiven(DMibNotGivenBack CEntry *_p);
CEntry *fg_PartOfOther(CEntry *_p, DMibReturnsPart() CEntry *_pOther);
CEntry *fg_IdPart(DMibReturnsPart() CEntry *_p);

struct CApp : CActor
{
	// A lookup in a plain map, given by value (the cell e30).
	TCFuture<int> f_W01()
	{
		CEntry *p = fg_IdPtr(mp_Plain.f_FindEqual(1));
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension{{.*}}
	}
	// An entry of a collection declared to lose entries, no guard (e29).
	TCFuture<int> f_W02()
	{
		CEntry *p = fg_IdPtr(mp_Items.f_FindEqual(1));
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension{{.*}}
	}
	// A const pointer by value, a pointer to const, a reference to a pointer.
	TCFuture<int> f_W03()
	{
		CEntry *p = fg_IdConstPtr(mp_Plain.f_FindEqual(1));
		CEntry const *q = fg_IdPtrToConst(mp_Plain.f_FindEqual(2));
		CEntry *r = fg_IdPtrRef(mp_Plain.f_FindEqual(3));
		co_await fg_Suspend();
		co_return p->m_Value + q->m_Value + r->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'q' refers into the data of the actor and is used after a suspension{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:39: warning: 'r' refers into the data of the actor and is used after a suspension{{.*}}
	}
	// The address of an element of a member (s41).
	TCFuture<int> f_W04()
	{
		int const *p = fg_IdIntPtr(&mp_Values[0]);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension{{.*}}
	}
	// A pointer loaded from a member of an entry that isn't declared static (t29).
	TCFuture<int> f_W05()
	{
		char const *p = fg_IdText(mp_Texts[1].m_pPlain);
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension{{.*}}
	}
	// A lookup made in the map given by its address, also a pointer to const,
	// through a local pointer and by a static member function.
	TCFuture<int> f_W06()
	{
		CPlainMap *pMap = &mp_Plain;
		CEntry *p = fg_FindP(&mp_Plain, 1);
		CEntry *q = fg_FindPC(&mp_Plain, 2);
		CEntry *r = fg_FindP(pMap, 3);
		CEntry *s = CHelper::fs_FindP(&mp_Plain, 4);
		co_await fg_Suspend();
		co_return p->m_Value + q->m_Value + r->m_Value + s->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'q' refers into the data of the actor and is used after a suspension{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:39: warning: 'r' refers into the data of the actor and is used after a suspension{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:52: warning: 's' refers into the data of the actor and is used after a suspension{{.*}}
	}
	// A lookup made in the actor given as `this`.
	TCFuture<int> f_W07()
	{
		CEntry *p = fg_ThisP(this, 1);
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension{{.*}}
	}
	// Declared to give a part of the argument (DMibReturnsPart).
	TCFuture<int> f_W08()
	{
		CEntry *p = fg_IdPart(mp_Plain.f_FindEqual(1));
		co_await fg_Suspend();
		co_return p->m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'p' refers into the data of the actor and is used after a suspension{{.*}}
	}
	// The by-reference twin, reported before this rule.
	TCFuture<int> f_W09()
	{
		CEntry &r = fg_IdRef(*mp_Plain.f_FindEqual(1));
		co_await fg_Suspend();
		co_return r.m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'r' refers into the data of the actor and is used after a suspension{{.*}}
	}

	// A body that can be seen to give something else.
	TCFuture<int> f_C01()
	{
		CEntry *p = fg_OtherVis(mp_Plain.f_FindEqual(1));
		co_await fg_Suspend();
		co_return p->m_Value; // C
	}
	// Declared to give a new object, not that argument, or a part of another.
	TCFuture<int> f_C02()
	{
		CEntry Local;
		CEntry *p = fg_IdNew(mp_Plain.f_FindEqual(1));
		CEntry *q = fg_IdNotGiven(mp_Plain.f_FindEqual(2));
		CEntry *r = fg_PartOfOther(mp_Plain.f_FindEqual(3), &Local);
		co_await fg_Suspend();
		co_return p->m_Value + q->m_Value + r->m_Value; // C
	}
	// A pointer whose value is static.
	TCFuture<int> f_C03()
	{
		char const *p = fg_IdText(mp_Texts[1].m_pStatic);
		co_await fg_Suspend();
		co_return *p; // C
	}
	// A local map given by its address; a lookup after the suspension.
	TCFuture<int> f_C04()
	{
		CPlainMap Local;
		CEntry *p = fg_FindP(&Local, 1);
		co_await fg_Suspend();
		CEntry *q = fg_FindP(&mp_Plain, 1);
		co_return p->m_Value + q->m_Value; // C
	}

	CPlainMap mp_Plain;
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
	TCMap<int, CTexts> mp_Texts;
	TCMap<int, int> mp_Values;
};
