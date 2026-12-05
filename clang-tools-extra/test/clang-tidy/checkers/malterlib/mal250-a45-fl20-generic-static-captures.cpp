// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DEF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Fix list 20 with reviews/audit-sixth-5 fC1: the DMibStaticStorage credit of a by-copy capture of a `mutable` generic
// closure. Each specialization of its call operator is a root of its own, verified in the order the roots are found,
// and they share the capture: a store into it in another specialization, or in a closure written there, is one into
// what this root reads. The credit holds only when no other specialization stores into the capture or forms a view of
// it that isn't const, whatever the order the roots are verified in (the same fact as the in-place credit's,
// mal250-a45-fl20-generic-closure-captures.cpp). Marks: // W wrong, // C correct code.
#include "malterlib-actor-phase.h"
namespace NA45GenericStatic
{
	struct CD { int m_V = 0; };
	void fg_Need(DMibStaticStorage CD *_p);
	CD *fg_Unknown();
	CD g_D;
	CD g_E;
	void f1() { auto L = [p = &g_D](auto t) mutable { if constexpr (sizeof(t) == 1) { auto I = [&] { p = fg_Unknown(); }; I(); } else fg_Need(p); }; L('a'); L(1); } // W, the writer a closure in the other specialization
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:140: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:140: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void f2() { auto L = [p = &g_D](auto t) mutable { if constexpr (sizeof(t) == 1) p = fg_Unknown(); else fg_Need(p); }; L(1); L('a'); L(1); } // W, the writer instantiated after the reader
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:113: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void f3() { auto L = [p = &g_D](auto t) mutable { if constexpr (sizeof(t) == 1) p = fg_Unknown(); else fg_Need(p); }; for (int i = 0; i < 2; ++i) { L(1); L('a'); } } // W
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:113: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void f4() { auto L = [p = &g_D](auto t) mutable { if constexpr (sizeof(t) == 1) { CD *&r = p; r = fg_Unknown(); } else fg_Need(p); }; L(1); L('a'); L(1); } // W, through a reference
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:129: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:129: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void f5() { auto L = [p = &g_D](auto t) mutable { if constexpr (sizeof(t) == 1) p = fg_Unknown(); else fg_Need(p); }; L('a'); L(1); } // W, the writer instantiated first
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:113: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void f6() { auto L = [p = &g_D](auto t) mutable { if constexpr (sizeof(t) == 1) [&] { p = fg_Unknown(); }(); else fg_Need(p); }; L('a'); L(1); } // W, a writer called in place
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:124: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:124: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void c1() { auto L = [p = &g_D](auto t) mutable { if constexpr (sizeof(t) == 1) p = &g_E; else fg_Need(p); }; L(1); L('a'); L(1); } // C, another static stored in the other specialization: the credit is withdrawn (a store in another specialization isn't judged)
// CHECK-MESSAGES-DEF: :[[@LINE-1]]:105: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:105: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void c2() { auto L = [p = &g_D](auto t) mutable { if constexpr (sizeof(t) == 1) (void)p; else fg_Need(p); }; L(1); L('a'); } // C, only read in the other
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void c3() { auto L = [p = &g_D](auto) mutable { fg_Need(p); }; L(1); L('a'); } // C, no store
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:58: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	void c4() { auto L = [p = &g_D](auto t) { if constexpr (sizeof(t) == 1) (void)t; fg_Need(p); }; L(1); L('a'); } // C, not mutable
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duratio{{.*}}
}

