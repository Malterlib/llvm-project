// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 CREDIT shape C30 of DMibStaticStorage: of an annotated pointer parameter, what it points to is static, not the pointers loaded from that (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CHolder { int *m_pValue; };
// C30: the slot the annotated parameter points to is static, not what is loaded from it.
TCFuture<int> fg_Loaded(DMibStaticStorage int **_ppValue) // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: TCFuture coroutine 'fg_Loaded' uses '_ppValue' after a suspe{{.*}}
{
	int *pValue = *_ppValue;
	co_await fg_Suspend();
	co_return *pValue;
}
TCFuture<int> fg_LoadedPlain(int **_ppValue) // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: TCFuture coroutine 'fg_LoadedPlain' uses '_ppValue' after a {{.*}}
{
	int *pValue = *_ppValue;
	co_await fg_Suspend();
	co_return *pValue;
}
TCFuture<int> fg_Slot(DMibStaticStorage int **_ppValue) // W (round 325: F, the type rule, as not annotated when not deeply static) what the static slot holds can be anything, but it is loaded after the suspension (round 323)
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: TCFuture coroutine 'fg_Slot' uses '_ppValue' after a suspens{{.*}}
{
	co_await fg_Suspend();
	co_return **_ppValue;
}
TCFuture<int> fg_Member(DMibStaticStorage CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Member' uses '_pHolder' after a suspe{{.*}}
{
	int *pValue = _pHolder->m_pValue;
	co_await fg_Suspend();
	co_return *pValue;
}
TCFuture<int> fg_Direct(DMibStaticStorage int const *_pValue) // C
{
	co_await fg_Suspend();
	co_return *_pValue;
}
TCFuture<int> fg_MemberPlain(CHolder const *_pHolder) // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: TCFuture coroutine 'fg_MemberPlain' uses '_pHolder' after a {{.*}}
{
	int *pValue = _pHolder->m_pValue;
	co_await fg_Suspend();
	co_return *pValue;
}
TCFuture<int> fg_Element(DMibStaticStorage int **_ppValues) // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: TCFuture coroutine 'fg_Element' uses '_ppValues' after a sus{{.*}}
{
	int *pValue = _ppValues[1];
	co_await fg_Suspend();
	co_return *pValue;
}
TCFuture<int> fg_StaticHolder(DMibStaticStorage CHolder const *_pHolder) // W (round 325: F, the type rule, as not annotated when not deeply static)
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: TCFuture coroutine 'fg_StaticHolder' uses '_pHolder' after a{{.*}}
{
	co_await fg_Suspend();
	co_return _pHolder->m_pValue != nullptr ? 1 : 0;
}
