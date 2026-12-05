// RUN: clang-tidy %s --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The lowering splices code the refusal walk (refusalOf, FlowSubset) didn't enter: a dynamic thread_local's
// initializer at each access, reached by a reference, a member access (`_S.ms_Value`), a structured binding's
// binding expression, another thread_local's initializer; and (mal250-review-spliced-refusals-resume.cpp) a resume
// registration's callback. A construct outside the subset there (here `&&Label` / `goto *`, in a lambda called in
// place) reached the lowering's `llvm_unreachable("refused by refusalOf")`: an abort with assertions, undefined
// behaviour without. The walk now enters every splice the lowering makes, by the lowering's own predicates
// (splicedThreadLocalInitializer, registrationCallback), and refuses the root. Also: the allocation and the deleting
// destructor of a discarded branch of `if constexpr` are no longer lowered (the walk doesn't enter it).

#include "malterlib-actor-phase.h"
struct CD { int m_X = 0; };
inline CD g_D;
DMibStaticStorage CD const *g_p;
int fg_Make();
struct CPair { int m_A; int m_B; };
CPair fg_Pair();
// Dynamic thread_locals whose initializers call a lambda in place with a computed goto.
thread_local int t_Value = [] { void *pLabel = &&Label; goto *pLabel; Label: return fg_Make(); }();
struct CS { static thread_local int ms_Value; };
thread_local int CS::ms_Value = [] { void *pLabel = &&Label; goto *pLabel; Label: return fg_Make(); }();
thread_local auto [t_A, t_B] = [] { void *pLabel = &&Label; goto *pLabel; Label: return fg_Pair(); }();
thread_local int t_Outer = t_Value + fg_Make();
// Named, by a reference, through a member, through a binding, through another's initializer.
void fg_Named() { g_p = &g_D; int Value = t_Value; (void)Value; }
void fg_Member(CS &_S) { g_p = &g_D; int Value = _S.ms_Value; (void)Value; }
void fg_Binding() { g_p = &g_D; int Value = t_A; (void)Value; }
void fg_Nested() { g_p = &g_D; int Value = t_Outer; (void)Value; }
// The allocation of a `new` in a discarded branch, with a placement argument the walk doesn't enter.
void *operator new(decltype(sizeof(0)), void *_p) noexcept;
void fg_Discarded() { g_p = &g_D; if constexpr (false) { Label: new ((void *)&&Label) int(0); } }

// CHECK: root t_Value refused: the address of a label @20:48
// CHECK: root CS::ms_Value refused: the address of a label @22:53
// CHECK: root [t_A, t_B] refused: the address of a label @23:52
// CHECK: root t_Outer refused: the address of a label @20:48
// CHECK: root fg_Named refused: the address of a label @20:48
// CHECK: root fg_Member refused: the address of a label @22:53
// CHECK: root fg_Binding refused: the address of a label @23:52
// CHECK: root fg_Nested refused: the address of a label @20:48
// CHECK: root fg_Discarded function @32
