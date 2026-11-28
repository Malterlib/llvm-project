// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.ThreadLocalTypes: 'CData'}}" -- -I %S/Inputs

// Round 324, thread-local findings 1 and 2 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
CPlain *g_pKept;
DMibReturnsThreadLocal CPlain &fg_Calling();

// 1: the override rule reaches a local class in a generic lambda's
// instantiation.
struct CGivenBase
{
	DMibReturnsGivenThreadLocal virtual CPlain &f_Get(int);
};
inline auto g_fMake = []<typename t_CBase>(t_CBase *)
{
	struct CLocal : t_CBase
	{
		CPlain &f_Get(int) override { return fg_Calling(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'f_Get' isn't declared to return thread-local data (DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: a reference to thread-local data is returned as a type that i{{.*}}
	};
	return 0;
};
inline int g_Made = g_fMake(static_cast<CGivenBase *>(nullptr));

// 2: an explicit specialization annotated only on a later declaration of its
// own is reported and credits nothing.
template <typename T> CPlain *fg_Get();
template <> CPlain *fg_Get<int>();
template <> DMibReturnsThreadLocal CPlain *fg_Get<int>(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'fg_Get<int>' is declared DMibReturnsThreadLocal here, but not{{.*}}
void fg_Keep()
{
	g_pKept = fg_Get<int>(); // C not credited: nothing is known of its result
}
