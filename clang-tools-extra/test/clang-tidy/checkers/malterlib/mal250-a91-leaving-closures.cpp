// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 91 item 4: a capture by a closure that leaves is a boundary, decided by the declaration: the captured
// variable's annotation, or of an init capture the annotated declaration its initializer loads (a value form is not
// inferred: use it in the body, or capture an annotated local); nothing is carried from the solve of the function
// that makes the closure. A closure called in place is a part of that body: called where it is written, kept in a
// local and only called there, or given to a parameter declared DMibRunsGivenFunctionInPlace.
// Lines marked W must warn, C must stay clean.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"

namespace NA91C
{
	struct CD { int m_V = 0; };
	inline CD g_D;
	CD const *fg_Any();
	void fg_Need(DMibStaticStorage CD const *_p);
	template <typename F> void fg_Keep(F &&_f) { static F s_f = static_cast<F &&>(_f); (void)s_f; }
	template <typename F> void fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
	inline void c1() { CD const *p = &g_D; fg_Keep([p] { fg_Need(p); }); } // W leaves: p isn't declared DMibStaticStorage
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	inline void c2() { DMibStaticStorage CD const *p = &g_D; fg_Keep([p] { fg_Need(p); }); } // C declared
	inline void c3() { DMibStaticStorage CD const *p = &g_D; fg_Keep([q = p] { fg_Need(q); }); } // C an init capture of an annotated local
	inline void c4() { CD const *p = &g_D; fg_Keep([q = p] { fg_Need(q); }); } // W an init capture of a plain local
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	inline void c5() { fg_Keep([q = &g_D] { fg_Need(q); }); } // W a value form isn't inferred: use &g_D in the body
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	inline void c6() { fg_Keep([] { fg_Need(&g_D); }); } // C its answer
	inline void c7() { CD const *p = &g_D; [p] { fg_Need(p); }(); } // C called where it is written
	inline void c8() { CD const *p = &g_D; auto l = [p] { fg_Need(p); }; l(); l(); } // C kept in a local and only called
	inline void c9() { CD const *p = &g_D; auto l = [p] { fg_Need(p); }; fg_Keep(l); } // W the local is given away
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	inline void c10() { CD const *p = &g_D; fg_InPlace([p] { fg_Need(p); }); } // C given to a parameter that runs it in place
	inline void c11() { CD const *p = fg_Any(); auto l = [p] { fg_Need(p); }; l(); } // W what it is made with isn't static
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to point to what has static storage duratio{{.*}}
}
