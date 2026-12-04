// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: both}}" -- -I %S/Inputs

// Assignment 41: a constant the lowering takes the value of (an immediate invocation) whose pointer designates an
// element of an array: each entry of the constant's path is an array index or a base or member, which only the type
// it steps from tells (the entry is a union of the two). An index of 8 or more was read as a pointer to a declaration
// and crashed the lowering (found on the real DistributedTrust_Connection.cpp once the members that never change made
// the engine run there). Nothing is reported.
#include "malterlib-concurrency.h"
struct CView { char const *m_p; int m_n; };
consteval CView fg_View(char const *_p) { return {_p + 10, 3}; }
struct CItem { int m_A; int m_B; };
constexpr CItem gc_Items[12] = {};
struct CRef { CItem const *m_p; int m_n; };
consteval CRef fg_Ref(int _i) { return {&gc_Items[_i], _i}; }
inline CView g_V;
inline CRef g_R;
struct CActorZ : CActor
{
	int const m_C = 0;
	void f_Literal() { g_V = fg_View("hello world, again"); }
	void f_Element() { g_R = fg_Ref(11); }
};
