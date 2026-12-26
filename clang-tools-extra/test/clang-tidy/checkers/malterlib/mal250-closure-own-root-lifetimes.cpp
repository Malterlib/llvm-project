// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs
// A closure that is lowered where it runs keeps its own root (R180 (d), R223): lifetimes that the closed list may clear, each wrong by one way.
#include "mal250-closure-own-root.h"
template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } template <typename F> void fg_EachD(DMibRunsGivenFunctionInPlace F &&_f) { for (int i = 0; i < 2; ++i) { CD t; _f(t); } }  bool fg_B(); void fg_May(); void fg_Keep(DMibKeepsArgument CD const &_d); int fg_KeepN(DMibKeepsArgument CD const &_d); void fg_Take(CMap &_m); int fg_TakeN(CMap &_m, int); struct CV { CD const *m_p = nullptr; }; void fg_Fill(CV &_v, CD const *_p);
// the lifetime rule, KeptConstParameters: stores the closed list clears, wrong by a way
void a01() { CD const *p = nullptr; { CD L; auto l = [&] { p = &L; }; l(); } g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a02() { CD const *p = nullptr; { CD L; fg_Run([&] { p = &L; }); } g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a03() { CD const *p = nullptr; fg_EachD([&](CD const &_r) { if (p) g_n = p->m_V; p = &_r; }); } // W the second run reads what the first was lent
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void a04() { CD const *p = nullptr; fg_Run([&] { CD L; if (p) g_n = p->m_V; p = &L; }); } // W a second run
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a05() { CD const *p = nullptr; auto l = [&] { CD L; if (p) g_n = p->m_V; p = &L; }; l(); l(); } // W the second call
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a06() { CD const *p = nullptr; auto l = [&] { CD L; p = &L; }; auto m = [&] { g_n = p->m_V; }; l(); m(); } // W read in another closure
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a07() { CD const *p = nullptr; auto l = [&] { CD L; p = &L; fg_May(); p = nullptr; }; try { l(); } catch (...) { if (p) g_n = p->m_V; } } // W by an exception
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a08() { CD const *p = nullptr; auto &r = p; auto l = [&] { CD L; p = &L; }; l(); g_n = r->m_V; } // W read by another name
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a09() { static CD const *s_p = nullptr; auto l = [&] { CD L; if (s_p) g_n = s_p->m_V; s_p = &L; }; l(); } // W the next call of the function
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a10() { CD const *p = nullptr; auto l = [&] { CD L; p = &L; }; l(); auto b = ^{ g_n = p->m_V; }; b(); } // W in a block
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'L' ends with its scope, but what refers to it is kept here in 'b', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void a11() { CD const *p = nullptr; for (int i = 0; i < 2; ++i) { auto l = [&] { CD L; if (p) g_n = p->m_V; p = &L; }; l(); } } // W in the next round
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a12() { CD const *p = nullptr; auto l = [&] { CD L; p = &L; goto End; End: ; }; l(); g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a13() { CD const *p = nullptr; auto l = [&] { CD L; if (fg_B()) { p = &L; return; } p = nullptr; }; l(); if (p) g_n = p->m_V; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a14() { CD const *p = nullptr; struct CEnd { CD const *&m_r; ~CEnd() { if (m_r) g_n = m_r->m_V; } } E{p}; auto l = [&] { CD L; p = &L; }; l(); p = nullptr; } // C
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a15() { CD const *p = nullptr; struct CEnd { CD const *&m_r; ~CEnd() { if (m_r) g_n = m_r->m_V; } } E{p}; auto l = [&] { CD L; p = &L; }; l(); } // W read by an end
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a16() { CD const *p = nullptr; auto l = [&](CD const &_d) { p = &_d; }; { CD L; l(L); } g_n = p->m_V; } // W by a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a17() { CD const *p = nullptr; auto l = [&](CD const &_d) { p = &_d; }; CD K; l(K); { CD L; l(L); } g_n = p->m_V; } // W by the second call
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a18() { CD const *p = nullptr; auto l = [&](CD const &_d) { p = &_d; }; l(CD()); g_n = p->m_V; } // W a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in what ends no later, o{{.*}}
void a19() { CD L; auto l = [&]() -> CD const * { return &L; }; g_pc = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a20() { auto l = [&]() -> CD const & { CD L; CD const &r = L; return r; }; g_n = l().m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a21() { CD const *p = nullptr; auto l = [&](bool b) { CD L; if (b) p = &L; else if (p) g_n = p->m_V; }; l(true); l(false); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
void a22() { CD L; auto l = [&] { g_pc = &L; }; fg_Run([&] { l(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a23() { CD L; TCFunction<void ()> f = [&] { g_pc = &L; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a24() { CD const *p = nullptr; { CD L; auto l = [&] { p = &L; }; l(); if (fg_B()) return; p = nullptr; } } // C
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L'{{.*}}
// two defects of one local
void b01() { CD L; auto l = [&] {
	fg_Keep(L); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
	return 1; };
	g_pc = l() ? &L : nullptr; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	}
void b02() { CD L; CV v; auto l = [&] {
	fg_Fill(v, &L); // ?
	return 1; };
	g_pc = l() ? &L : nullptr; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	g_pc = v.m_p; } // W
void b03() { CD L; CV v; auto l = [&] { v.m_p = &L; return 1; }; auto m = [&] {
	return v.m_p; // ?
	};
	g_pc = (l(), m()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b04() { CD L; auto l = [&] { return fg_KeepN(L); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
	fg_KeepN(L) + l(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
	}
