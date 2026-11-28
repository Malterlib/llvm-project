// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData', malterlib-coroutine-thread-local-reference.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 323, thread-local findings 1-3 (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
struct CData { int m_Value; };
CData *g_pKept;
DMibReturnsThreadLocal CPlain &fg_Hidden();

// 1: the override rule decided on the instantiated classes: no `override`
// keyword, a nested class of a class template, a partial specialization.
struct CGivenBase
{
	DMibReturnsGivenThreadLocal virtual CPlain &f_Get(int);
};
template <typename t_CBase>
struct TCNoKeyword : t_CBase
{
	CPlain &f_Get(int) { return fg_Hidden(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Get' isn't declared to return thread-local data (DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:30: warning: a reference to thread-local data is returned as a type that i{{.*}}
};
inline TCNoKeyword<CGivenBase> g_NoKeyword;
template <typename t_CBase>
struct TCOuter
{
	struct CInner : t_CBase
	{
		CPlain &f_Get(int) override { return fg_Hidden(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'f_Get' isn't declared to return thread-local data (DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: a reference to thread-local data is returned as a type that i{{.*}}
	};
};
inline TCOuter<CGivenBase>::CInner g_Inner;
template <typename t_CBase, typename t_CType>
struct TCPartial;
template <typename t_CBase, typename t_CType>
struct TCPartial<t_CBase, t_CType *> : t_CBase
{
	CPlain &f_Get(int) override { return fg_Hidden(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Get' isn't declared to return thread-local data (DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: a reference to thread-local data is returned as a type that i{{.*}}
};
inline TCPartial<CGivenBase, int *> g_Partial;

// 2: an implicit conversion to `void *` is a conversion as in B.
DMibReturnsThreadLocal void *fg_AsVoid() { return &fg_Hidden(); } // C

// 3: DMibReturnsPart only adds; the result type still identifies.
struct CHolder { CData m_Data; };
CData &fg_PartOf(DMibReturnsPart() CHolder &_Holder);
void fg_Keep(CHolder &_Holder)
{
	g_pKept = &fg_PartOf(_Holder); // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a pointer to thread-local data is stored in the variable 'g_pK{{.*}}
}
TCFuture<int> fg_Wait();
TCFuture<int> fg_KeepAcross(CHolder &_Holder)
{
	CData &Data = fg_PartOf(_Holder);
	co_await fg_Wait();
	co_return Data.m_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'Data' refers to thread-local data of the thread that ran bef{{.*}}
}
