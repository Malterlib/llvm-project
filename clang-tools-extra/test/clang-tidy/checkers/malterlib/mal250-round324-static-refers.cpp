// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 324, "can refer" refined by declarations: a record can carry a value
// borrowed from a DMibStaticStorage parameter only when it holds, by
// containment, a pointer, reference, view or iterator member not declared
// DMibStaticStorage (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CStatement { int m_Value = 0; };
inline CStatement const gc_Statement{1};
struct CAnnotated { DMibStaticStorage CStatement const *m_pStatement = nullptr; int m_Count = 0; };
struct CNested { CAnnotated m_Inner; CAnnotated m_aInner[2]; int (*m_fCreate)() = nullptr; };
struct COneUnannotated { DMibStaticStorage CStatement const *m_pStatement = nullptr; int const *m_pOther = nullptr; };
struct CNestedUnannotated { CAnnotated m_Inner; COneUnannotated m_Other; };
struct CNameStrPtr { char const *m_pStr = nullptr; };
struct CWithView { DMibStaticStorage CStatement const *m_pStatement = nullptr; CNameStrPtr m_Name; };
struct CHolder { CStatement const *m_pStatement = nullptr; };
CAnnotated fg_Annotated(CHolder const *_pHolder);
CNested fg_Nested(CHolder const *_pHolder);
COneUnannotated fg_One(CHolder const *_pHolder);
CNestedUnannotated fg_NestedOne(CHolder const *_pHolder);
CWithView fg_View(CHolder const *_pHolder);
struct CCache { CAnnotated m_Kept; CNested m_Nested; COneUnannotated m_One; CWithView m_View; };
CCache g_Cache;

// Not borrowed: every referring member is declared so, also nested, and a
// pointer to a function points to code.
TCFuture<int> fg_AllAnnotated(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static)
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_AllAnnotated' uses '_pHolder' after a{{.*}}
{
	CAnnotated Annotated = fg_Annotated(_pHolder);
	CNested Nested = fg_Nested(_pHolder);
	g_Cache.m_Kept = Annotated; // C storable
	g_Cache.m_Nested = Nested; // C
	co_await fg_Wait();
	co_return Annotated.m_pStatement->m_Value + Nested.m_Inner.m_pStatement->m_Value;
}
// Borrowed: one referring member that isn't declared so, also nested.
TCFuture<int> fg_OneUnannotated(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: TCFuture coroutine 'fg_OneUnannotated' uses '_pHolder' after{{.*}}
{
	COneUnannotated One = fg_One(_pHolder);
	co_await fg_Wait();
	co_return *One.m_pOther;
}
TCFuture<int> fg_NestedUnannotated(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: TCFuture coroutine 'fg_NestedUnannotated' uses '_pHolder' af{{.*}}
{
	CNestedUnannotated Nested = fg_NestedOne(_pHolder);
	co_await fg_Wait();
	co_return *Nested.m_Other.m_pOther;
}
TCFuture<int> fg_StoreOne(DMibStaticStorage CHolder const *_pHolder) // C
{
	g_Cache.m_One = fg_One(_pHolder); // C (round 325: F, the type rule, as not annotated when not deeply static) stored where it isn't followed
	co_return 0;
}
// Borrowed: a view member.
TCFuture<int> fg_ViewMember(DMibStaticStorage CHolder const *_pHolder) // C
{
	g_Cache.m_View = fg_View(_pHolder); // C (round 325: F, the type rule, as not annotated when not deeply static)
	co_return 0;
}
