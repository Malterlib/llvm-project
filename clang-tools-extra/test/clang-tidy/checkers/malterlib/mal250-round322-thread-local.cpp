// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData', malterlib-thread-local-storage.ThreadLocalTemplates: 'TCPerThread'}}" -- -I %S/Inputs

// Round 322, thread-local findings 1-5 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
CPlain g_Shared;
CPlain *g_pKept;
DMibReturnsThreadLocal CPlain &fg_Hidden();
TCFuture<int> fg_Wait();

// 1: an annotated function vouches for its result only; its parameters get
// the ordinary analysis.
DMibReturnsThreadLocal CPlain *fg_KeepAnnotated(CPlain *_p)
{
	g_pKept = _p;
	return &fg_Hidden();
}
void fg_GiveAnnotated()
{
	(void)fg_KeepAnnotated(&fg_Hidden()); // W given to a function that stores it
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: {{.*}}
}

// 2: a co_return is verified by list D like a return.
DMibReturnsGivenThreadLocal TCFuture<CPlain *> fg_CoGiven(int)
{
	co_await fg_Wait();
	co_return &fg_Hidden(); // W the calling thread's
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'fg_CoGiven' is declared to return thread-local data of the th{{.*}}
}
DMibReturnsThreadLocal TCFuture<CPlain *> fg_CoCalling()
{
	co_await fg_Wait();
	co_return &fg_Hidden(); // C
}

// 3: on a lambda, a misuse, credited nowhere.
void fg_Lambda()
{
	auto fGet = [] DMibReturnsThreadLocal () -> CPlain * { return &g_Shared; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: a lambda is declared to return thread-local data (DMibReturnsT{{.*}}
	(void)fGet;
}

// 4: the override rule on an instantiation, through a dependent base.
struct CGivenBase
{
	DMibReturnsGivenThreadLocal virtual CPlain &f_Get(int);
};
template <typename t_CBase>
struct TCDerived : t_CBase
{
	CPlain &f_Get(int) override { return fg_Hidden(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Get' isn't declared to return thread-local data (DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: a reference to thread-local data is returned as a type that i{{.*}}
};
inline TCDerived<CGivenBase> g_Derived;

// 5: an annotated member function of a ThreadLocalTemplates class is verified.
template <typename t_CData>
struct TCPerThread
{
	DMibReturnsThreadLocal t_CData *f_Get() { return &m_Shared; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'f_Get' is declared to return thread-local data of the thread{{.*}}
	t_CData m_Shared;
};
inline CPlain *g_pUsed = TCPerThread<CPlain>().f_Get(); // W (what it is declared to give is kept in a global)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a pointer to thread-local data is stored in the variable 'g_pU{{.*}}
