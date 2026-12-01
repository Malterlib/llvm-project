// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, item 5 (the third engine audit's v6b): a refused construct in a default member initializer is
// reported at the construct; a NOLINT there reaches it, one on the class no longer does.
#include "malterlib-actor-phase.h"
void fg_Need(DMibStaticStorage int const *_p);
int *fg_Plain();
struct CDmiA
{
	DMibStaticStorage int const *m_p = [] { void *pLabel = &&L7; L7: (void)pLabel; return fg_Plain(); }(); // NOLINT
};
void ra() { CDmiA d; (void)d; }
struct CDmiB // NOLINT
{
	DMibStaticStorage int const *m_p = [] { void *pLabel = &&L7; L7: (void)pLabel; return fg_Plain(); }();
// CHECK-NOTES: :[[@LINE-1]]:57: warning: 'CDmiB' is not analysed by the malterlib checks because it uses the address of a label; nothing in i{{.*}}
};
void rb() { CDmiB d; (void)d; }
struct CDmiC
{
	CDmiC() {}
	CDmiC(int) {}
	DMibStaticStorage int const *m_p = [] { void *pLabel = &&L7; L7: (void)pLabel; return fg_Plain(); }();
// CHECK-NOTES: :[[@LINE-1]]:57: warning: 'CDmiC' is not analysed by the malterlib checks because it uses the address of a label; nothing in i{{.*}}
// CHECK-NOTES: :[[@LINE-4]]:2: note: 'CDmiC' is not analysed because it uses that construct{{.*}}
// CHECK-NOTES: :[[@LINE-4]]:2: note: 'CDmiC' is not analysed because it uses that construct{{.*}}
};
struct CDmiD
{
	DMibStaticStorage int const *m_p = [] { void *pLabel = &&L7; L7: (void)pLabel; return fg_Plain(); }();
// CHECK-NOTES: :[[@LINE-1]]:57: warning: 'CDmiD' is not analysed by the malterlib checks because it uses the address of a label; nothing in i{{.*}}
// CHECK-NOTES: :[[@LINE-4]]:8: note: 'CDmiD' is not analysed because it uses that construct{{.*}}
// CHECK-NOTES: :[[@LINE+3]]:7: note: 'fg_MakeD' is not analysed because it uses that construct{{.*}}
// CHECK-NOTES: :[[@LINE-4]]:31: note: 'm_p' is not analysed because it uses that construct{{.*}}
};
CDmiD fg_MakeD() { return CDmiD{}; }
CDmiD *fg_NewD() { return new CDmiD; }
