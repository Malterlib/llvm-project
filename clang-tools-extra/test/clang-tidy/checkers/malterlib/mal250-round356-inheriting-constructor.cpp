// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 356, entries-of finding 2: every constructor clang makes is a
// verification root for what it initializes: the INHERITING constructor of
// `using Base::Base` is judged exactly like the same constructor written out
// (members(): default member initializers, the defaulted arguments of a
// collection's constructor), reported where clang makes it, at the
// using-declaration. The "needs a value" rules of the other annotations are
// told at the declaration whatever constructor runs (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPoolEntry { CIntrusiveTestLink m_TestLink; int m_Client = 0; };
extern CPoolEntry *g_pForeign;
inline int g_Static = 0;
namespace NR356I
{
	template <typename t_CValue> struct TCLinkedList { t_CValue &f_InsertLast(); t_CValue *f_GetFirst(); };
	template <typename t_CValue> struct DMibIntrusiveCollection TCFreeList
	{
		TCFreeList(t_CValue *_pFirst = g_pForeign);
		t_CValue *f_Pop();
		void f_InsertLast(t_CValue *_pValue);
	};
	template <typename t_CValue> struct DMibIntrusiveCollection TCEmptyList
	{
		TCEmptyList();
		t_CValue *f_Pop();
		void f_InsertLast(t_CValue *_pValue);
	};
}
struct CBaseActor : CPhaseActor { CBaseActor(int); };
struct CActorInherit : CBaseActor
{
	using CBaseActor::CBaseActor; // W (not reported by 7621b778fe18): the inheriting constructor makes mp_Free holding what isn't an entry
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
	DMibActorEntries(Destroy) NR356I::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR356I::TCFreeList<CPoolEntry> mp_Free;
};
CActorInherit g_Inherit(1);
struct CActorWritten : CBaseActor
{
	CActorWritten() : CBaseActor(1) {} // W: control: the same constructor written out
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not {{.*}}
	DMibActorEntries(Destroy) NR356I::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR356I::TCFreeList<CPoolEntry> mp_Free;
};
struct CActorInheritCorrect : CBaseActor
{
	using CBaseActor::CBaseActor; // C: an inheriting constructor whose members are made right
	DMibActorEntries(Destroy) NR356I::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR356I::TCEmptyList<CPoolEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent = nullptr;
	DMibStaticStorage int const *m_pStatic = &g_Static;
};
CActorInheritCorrect g_InheritCorrect(1);
struct CActorInheritNoValue : CBaseActor
{
	using CBaseActor::CBaseActor; // C: an inheriting constructor of members that have no default member initializer
	DMibActorEntries(Destroy) NR356I::TCLinkedList<CPoolEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CPoolEntry *m_pCurrent; // W: an entries-of pointer with no default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_pCurrent' is declared to point to an entry (DMibActorEntriesOf), but has no default member initializer, so {{.*}}
	DMibStaticStorage int const *m_pStatic; // W: a static pointer with no default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), but has no default m{{.*}}
};
CActorInheritNoValue g_InheritNoValue(1);
