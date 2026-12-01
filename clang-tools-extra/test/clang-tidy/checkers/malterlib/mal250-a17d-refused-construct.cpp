// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, item 5 (the third engine audit): the "not analysed" warning is at the refused construct itself,
// wherever it is written (inside a default member initializer or a default argument too), once per construct
// whatever the number of functions it refuses, which notes name; a NOLINT at the construct reaches it.
#include "malterlib-actor-phase.h"
int *fg_Plain();
// Used by two constructors and by braces: one warning, at the construct.
struct CUsed
{
	CUsed() {}
	CUsed(int) {}
	DMibStaticStorage int const *m_p = [] { void *pLabel = &&L1; L1: (void)pLabel; return fg_Plain(); }();
// CHECK-NOTES: :[[@LINE-1]]:57: warning: 'CUsed' is not analysed by the malterlib checks because it uses the address of a label; nothing in i{{.*}}
// CHECK-NOTES: :[[@LINE-4]]:2: note: 'CUsed' is not analysed because it uses that construct{{.*}}
// CHECK-NOTES: :[[@LINE-4]]:2: note: 'CUsed' is not analysed because it uses that construct{{.*}}
	int m_i = 0;
};
CUsed fg_Braces() { return CUsed{}; }
// An aggregate's, used by braces in two functions.
struct CAggregate
{
	DMibStaticStorage int const *m_p = [] { void *pLabel = &&L5; L5: (void)pLabel; return fg_Plain(); }();
// CHECK-NOTES: :[[@LINE-1]]:57: warning: 'fg_Aggregate' is not analysed by the malterlib checks because it uses the address of a label; nothi{{.*}}
// CHECK-NOTES: :[[@LINE+5]]:12: note: 'fg_Aggregate' is not analysed because it uses that construct{{.*}}
// CHECK-NOTES: :[[@LINE-3]]:31: note: 'm_p' is not analysed because it uses that construct{{.*}}
// CHECK-NOTES: :[[@LINE+4]]:12: note: 'fg_Aggregate2' is not analysed because it uses that construct{{.*}}
	int m_i = 0;
};
CAggregate fg_Aggregate() { return CAggregate{.m_i = 1}; }
CAggregate fg_Aggregate2() { return CAggregate{}; }
// A NOLINT at the construct suppresses it, for every function it refuses.
struct CSuppressed
{
	DMibStaticStorage int const *m_p = [] { void *pLabel = &&L2; L2: (void)pLabel; return fg_Plain(); }(); // NOLINT
	int m_i = 0;
};
CSuppressed fg_SuppressedBraces() { return CSuppressed{.m_i = 1}; }
CSuppressed fg_SuppressedBraces2() { return CSuppressed{}; }
// A NOLINT on the class or a constructor no longer reaches it: it is at the construct.
struct CNotThere // NOLINT
{
	CNotThere() {} // NOLINT
	DMibStaticStorage int const *m_p = [] { void *pLabel = &&L3; L3: (void)pLabel; return fg_Plain(); }();
// CHECK-NOTES: :[[@LINE-1]]:57: warning: 'CNotThere' is not analysed by the malterlib checks because it uses the address of a label; nothing {{.*}}
};
// A default argument: at the construct, not at the call.
void fg_Default(DMibStaticStorage int const *_p = [] { void *pLabel = &&L4; L4: (void)pLabel; return fg_Plain(); }());
// CHECK-NOTES: :[[@LINE-1]]:71: warning: '_p' is not analysed by the malterlib checks because it uses the address of a label; nothing in it i{{.*}}
// CHECK-NOTES: :[[@LINE-2]]:46: note: '_p' is not analysed because it uses that construct{{.*}}
// CHECK-NOTES: :[[@LINE+1]]:6: note: 'fg_UsesDefault' is not analysed because it uses that construct{{.*}}
void fg_UsesDefault() { fg_Default(); }
