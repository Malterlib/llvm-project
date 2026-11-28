// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, static-storage finding 2: "before it has its value" covers what
// is reached through the variable being initialized (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
#pragma clang diagnostic ignored "-Wuninitialized"
struct CDesc { int m_Id = 0; };
inline constexpr CDesc gc_Desc{1};
struct CPair
{
	DMibStaticStorage CDesc const *m_pA = nullptr;
	DMibStaticStorage CDesc const *m_pB = nullptr;
};
void fg_Need(DMibStaticStorage CDesc const *_p);
void fg_Probe()
{
	CPair X{X.m_pB, nullptr}; // W (not reported by 023bd083b264) m_pB is read before it has its value
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	CPair Y{.m_pA = Y.m_pB}; // W (not reported by 023bd083b264)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	CPair Z = {Z.m_pA}; // W (not reported by 023bd083b264) itself
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_pA' is declared to point to what has static storage duration (DMibStaticStorage), but w{{.*}}
	DMibStaticStorage CDesc const *p = p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what{{.*}}
	(void)X; (void)Y; (void)Z; (void)p;
}
