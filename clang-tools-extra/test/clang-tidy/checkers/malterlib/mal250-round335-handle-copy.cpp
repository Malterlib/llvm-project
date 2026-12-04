// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, thread-local finding 2: a copy or move of an iterator or a
// handle out of a place is a load of that place, judged as a pointer read
// from it (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
CPlain g_Shared[4];
struct CIt {
	CPlain *m_p;
	CPlain &operator*() const { return *m_p; }
	CPlain *operator->() const { return m_p; }
};
struct CHolder { CIt m_It; CPlain *m_p; };
thread_local CHolder t_Holder;
thread_local CIt t_It;
thread_local CPlain *t_p;

DMibReturnsThreadLocal inline CIt fg_ItMember()
{
	return t_Holder.m_It; // W (not reported by 023bd083b264) a load of the place
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_ItMember' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
}
DMibReturnsThreadLocal inline CIt fg_ItWhole()
{
	return t_It; // W (not reported by 023bd083b264)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_ItWhole' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
}
DMibReturnsThreadLocal inline CIt fg_ItLocal()
{
	CIt It = t_It;
	return It; // W (not reported by 023bd083b264)
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_ItLocal' is declared to return thread-local data of the thread that calls it (DMibRetu{{.*}}
}
DMibReturnsThreadLocal inline CPlain *fg_PtrMember()
{
	return t_Holder.m_p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_PtrMember' is declared to return thread-local data of the thread that calls it (DMibRe{{.*}}
}
DMibReturnsThreadLocal inline CPlain *fg_PtrWhole()
{
	return t_p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_PtrWhole' is declared to return thread-local data of the thread that calls it (DMibRet{{.*}}
}
DMibReturnsThreadLocal CIt fg_Given();
DMibReturnsThreadLocal inline CIt fg_ItCall() { return fg_Given(); } // C a prvalue
DMibReturnsThreadLocal inline CIt fg_ItTracked() { CIt It = fg_Given(); return It; } // C a tracked local
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'fg_ItTracked' is declared to return thread-local data of the thread that calls it (DMibReturnsThrea{{.*}}
void fg_Init() { t_It.m_p = &g_Shared[0]; t_Holder.m_It.m_p = &g_Shared[1]; }
