// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 351, static-storage finding 2: "a specialization is covered only by
// its own annotation" holds for static data members of class templates too:
// an explicit specialization without the annotation is neither verified nor
// credited; with its own annotation it is (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
int const *fg_Heap();
inline constexpr int gc_Value = 1;
template <class T> struct CS { DMibStaticStorage static int const *ms_p; };
template <> int const *CS<int>::ms_p = fg_Heap(); // C (reported by 81043598c645): not annotated, not verified
template <> DMibStaticStorage int const *CS<long>::ms_p = fg_Heap(); // W its own annotation, verified
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'ms_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it h{{.*}}
template <> DMibStaticStorage int const *CS<char>::ms_p = &gc_Value; // C
template <class T> DMibStaticStorage int const *g_p = nullptr;
template <> int const *g_p<int> = fg_Heap(); // C the variable template form
void fg_Use(DMibStaticStorage int const *_p);
void fg_Calls()
{
	fg_Use(CS<int>::ms_p); // W (not reported by 81043598c645): not credited
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
	fg_Use(CS<long>::ms_p); // C credited by its own annotation
	fg_Use(g_p<int>); // W not credited
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
}
