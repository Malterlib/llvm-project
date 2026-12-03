// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 333, static-storage findings 1-4 (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
#pragma clang diagnostic ignored "-Wuninitialized"
struct CDesc { int m_Value = 0; };
inline CDesc g_Desc;
void fg_Need(DMibStaticStorage CDesc const *_p);
void fg_NeedRef(DMibStaticStorage CDesc const &_Desc);
DMibStaticStorage inline CDesc const *const g_pStatic = &g_Desc;

// 1: not proven by its own annotation before it has its value.
struct CA
{
	CA() : m_pA(m_pB) {} // W (not reported by d4c2d57ed50d) declared after
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
	CA(int) : m_pA(m_pA) {} // W (not reported by d4c2d57ed50d) itself
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
	CA(char) : m_pB(m_pA) {} // C declared before
	DMibStaticStorage CDesc const *m_pA = nullptr;
	DMibStaticStorage CDesc const *m_pB = nullptr;
	DMibStaticStorage CDesc const *m_pC = m_pD; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_pC' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
	DMibStaticStorage CDesc const *m_pD = nullptr;
};
void fg_Own()
{
	DMibStaticStorage CDesc const *s = s; // W (not reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 's' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
	fg_Need(s);
}

// 2: writing an object's whole representation is a stated limit; into the
// member itself it is reported.
struct CHolder { DMibStaticStorage CDesc const *m_p = nullptr; };
void fg_Bits(CDesc const *_pLocal)
{
	CHolder Holder;
	__builtin_memcpy(&Holder.m_p, &_pLocal, sizeof _pLocal); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here{{.*}}
	__builtin_memcpy(&Holder, &_pLocal, sizeof _pLocal); // C a stated limit
	fg_Need(Holder.m_p);
}

// 3: an explicit specialization doesn't state what it inherits.
template <typename T> void fg_Take(DMibStaticStorage T const *_p);
template <> void fg_Take<CDesc>(CDesc const *_p); // C (reported by d4c2d57ed50d)

// 4: a by-reference init capture is judged by its initializer.
void fg_Captures()
{
	[&r = g_Desc] { fg_NeedRef(r); }(); // C (reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_Desc' is declared to refer to what has static storage duration (DMibStaticStorage), but what is gi{{.*}}
	[&rp = g_pStatic] { fg_Need(rp); }(); // C (reported by d4c2d57ed50d)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given{{.*}}
}
