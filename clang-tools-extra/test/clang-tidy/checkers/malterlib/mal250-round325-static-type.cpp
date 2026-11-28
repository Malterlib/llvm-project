// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 325, VERIFY-GRAMMAR F: a DMibStaticStorage parameter is credited only
// when what it refers to is deeply static by its type; else it is judged as
// not declared so, and a note names what prevents it (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CStatement { int m_Value = 0; };
struct DMibIntrusiveLink CLink { CLink *m_pNext = nullptr; };
struct CPart { DMibStaticStorage int const *m_pValue = nullptr; };
struct CDeep
{
	int m_Value = 0;
	DMibStaticStorage CStatement const *m_pStatement = nullptr;
	int (*m_fCreate)() = nullptr;
	CLink m_Link;
	NMib::NContainer::TCVector<CPart> m_Parts;
	CPart m_aParts[2];
};

// Deeply static: nothing derived from it is followed.
TCFuture<int> fg_Deep(DMibStaticStorage CDeep const *_pDeep) // C
{
	CStatement const *pStatement = _pDeep->m_pStatement;
	int const *pValue = _pDeep->m_aParts[0].m_pValue;
	co_await fg_Wait();
	co_return pStatement->m_Value + *pValue + _pDeep->m_Value;
}

struct CPlain { int *m_pValue = nullptr; };
struct CNested { DMibStaticStorage CPlain const *m_pPlain = nullptr; };
struct CView { char const *m_pStr = nullptr; };
struct CNameStrPtr { char const *m_pStr = nullptr; };
struct CHoldsView { CNameStrPtr m_Name; };
struct CHoldsShared { NMib::NStorage::TCSharedPointer<CStatement> m_pShared; int m_Value = 0; };
struct CMutable { DMibStaticStorage mutable CStatement const *m_pCache = nullptr; };
union CUnion { int m_Int; float m_Float; };
struct CToMutable { DMibStaticStorage CStatement *m_pStatement = nullptr; };

TCFuture<int> fg_Unannotated(DMibStaticStorage CPlain const *_pPlain) // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: TCFuture coroutine 'fg_Unannotated' uses '_pPlain' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: note: '_pPlain' is declared DMibStaticStorage, but what it refers to isn't deeply static, so the annotation credits nothing here: 'm_pValue' of 'CPlain' isn't declared DMibStaticStorage
{
	co_await fg_Wait();
	co_return _pPlain->m_pValue != nullptr;
}
TCFuture<int> fg_Nested(DMibStaticStorage CNested const *_pNested) // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Nested' uses '_pNested' after a susp{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: note: {{.*}}: 'm_pValue' of 'CPlain' isn't declared DMibStaticStorage
{
	co_await fg_Wait();
	co_return _pNested->m_pPlain != nullptr;
}
TCFuture<int> fg_View(DMibStaticStorage CHoldsView const *_pHolds) // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: TCFuture coroutine 'fg_View' uses '_pHolds' after a suspen{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: note: {{.*}}: 'm_Name' of 'CHoldsView' is a view
{
	co_await fg_Wait();
	co_return _pHolds->m_Name.m_pStr != nullptr;
}
TCFuture<int> fg_Shared(DMibStaticStorage CHoldsShared const *_pHolds) // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: TCFuture coroutine 'fg_Shared' uses '_pHolds' after a suspe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: note: {{.*}}: 'm_pShared' of 'CHoldsShared' is an owner that doesn't keep what it owns const
{
	co_await fg_Wait();
	co_return _pHolds->m_Value;
}
TCFuture<int> fg_Mutable(DMibStaticStorage CMutable const *_pMutable) // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: TCFuture coroutine 'fg_Mutable' uses '_pMutable' after a sus{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: note: {{.*}}: 'm_pCache' of 'CMutable' is mutable and can refer to anything
{
	co_await fg_Wait();
	co_return _pMutable->m_pCache != nullptr;
}
TCFuture<int> fg_Union(DMibStaticStorage CUnion const *_pUnion) // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: TCFuture coroutine 'fg_Union' uses '_pUnion' after a suspe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: note: {{.*}}: it is a union
{
	co_await fg_Wait();
	co_return _pUnion->m_Int;
}
TCFuture<int> fg_NotConst(DMibStaticStorage CStatement *_pStatement) // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: TCFuture coroutine 'fg_NotConst' uses '_pStatement' after a {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: note: {{.*}}: it isn't const
{
	co_await fg_Wait();
	co_return _pStatement->m_Value;
}
TCFuture<int> fg_ToMutable(DMibStaticStorage CToMutable const *_pTo) // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_ToMutable' uses '_pTo' after a suspens{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: note: {{.*}}: 'm_pStatement' of 'CToMutable' points or refers to what isn't const
{
	co_await fg_Wait();
	co_return _pTo->m_pStatement != nullptr;
}
