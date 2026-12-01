// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 2 (F1, the fourth engine audit's var/a1a.cpp): a closure that isn't called in place leaves with
// everything it captures by reference, where it is made; only a lambda called in place is followed (CONTRACTS.md §2.5.0
// after the fourth audit). Every report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Attack 1(a): a view of an annotated slot in a local the engine may wrongly believe exact.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
TCFuture<int> fg_Later();
void fg_TakeConstRef(int const **const &_pp);
void fg_WriteVia(int const ***_ppp, int const *_pF);
template <typename F> void fg_Call(F &&_f) { _f(); }
template <typename F> void fg_CallC(F const &_f) { _f(); }
// a1: a const local pointer holding a view: const local is exact, but the pointee isn't const
void a1(int const *_pF) { int const **const pp = &g_p; *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a2: const local holding a view, handed out by const reference (const local exempt from "taken"): the callee may write through *pp
void a2(int const *_pF) { int const **const pp = &g_p; fg_TakeConstRef(pp); (void)_pF; } // B? leaves: callee can write **pp
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// a3: a non-const local whose address is taken by a closure called in place, written in the lambda
void a3(int const *_pF) { int const **pp = nullptr; [&] { pp = &g_p; }(); *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a4: a view in a local, local captured by reference by a closure given to a non-keeping callee that WRITES it
void a4(int const *_pF) { int Local = 0; int const *pL = &Local; int const **pp = &g_p; fg_Call([&] { pp = &pL; }); *pp = _pF; (void)Local; } // C? the write goes to pL then
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:98: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:123: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void a5(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; fg_Call([&] { pp = &g_p; }); *pp = _pF; } // B the lambda redirects pp to g_p
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void a5c(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; fg_CallC([&] { pp = &g_p; }); *pp = _pF; } // B by const ref callee
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// a6: structured binding of a struct holding a view
struct SV { int const **m_pp; int m_i; };
void a6(int const *_pF) { SV s{&g_p, 0}; auto [pp, i] = s; *pp = _pF; (void)i; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void a6b(int const *_pF) { SV s{nullptr, 0}; auto &[pp, i] = s; pp = &g_p; *s.m_pp = _pF; (void)i; } // B via binding by ref
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a7: range-for variable over an array of views
void a7(int const *_pF) { int const **Arr[2] = {&g_p, &g_p}; for (int const **pp : Arr) *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:82: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:95: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void a7b(int const *_pF) { int const **Arr[2] = {nullptr, nullptr}; for (int const **&pp : Arr) pp = &g_p; *Arr[1] = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:102: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:118: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a8: coroutine parameter copy holding a view
TCFuture<int> a8(int const **_pp, int const *_pF) { co_await fg_Later(); *_pp = _pF; co_return 0; } // C (no annotation visible; caller passes &g_p: leaves at the call)
void a8c(int const *_pF) { (void)a8(&g_p, _pF); } // B leaves at the call
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// a9: a lambda local called in place that writes the view into an outer local by reference
void a9(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; [&]() { int const **&r = pp; r = &g_p; }(); *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a10: a local whose address is taken by a reference local (folded?) then written through
void a10(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; int const **&r = pp; r = &g_p; *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void a10b(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; auto &&r = (pp); r = &g_p; *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a11: through a pointer-to-pointer local (address of the view-holding local taken)
void a11(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; int const ***ppp = &pp; *ppp = &g_p; *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:118: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a12: through a callee writing it (taken: should be OPEN)
void a12(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; fg_WriteVia(&pp, nullptr); *pp = _pF; } // C? (callee could make pp=&g_p only from its own access: g_p global; callee writing &g_p into pp is its own report)
// a13: in-place lambda with by-ref capture writes a const local? (UB, skip) ; init-capture by reference
void a13(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; [&r = pp] { r = &g_p; }(); *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:108: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a14: decomposition of an array
void a14(int const *_pF) { int const **Arr[2] = {nullptr, nullptr}; auto &[x, y] = Arr; y = &g_p; *Arr[1] = _pF; (void)x; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a15: union? memory. a const struct local holding a view
void a15(int const *_pF) { SV const s{&g_p, 0}; *s.m_pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a16: const local array of views
void a16(int const *_pF) { int const **const Arr[1] = {&g_p}; *Arr[0] = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void a17(int const *_pF, int _i) { int const **const Arr[2] = {&g_p, nullptr}; *Arr[_i] = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a18: goto/loop: the view assigned in a later iteration
void a18(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; for (int i = 0; i < 2; ++i) { *pp = _pF; pp = &g_p; } } // B
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a19: switch fallthrough
void a19(int const *_pF, int _n) { int const *pL = nullptr; int const **pp = &pL; switch (_n) { case 0: pp = &g_p; [[fallthrough]]; case 1: *pp = _pF; } } // B
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// a20: exception path: assigned in try, written in catch
void fg_MayThrow();
void a20(int const *_pF) { int const *pL = nullptr; int const **pp = &pL; try { pp = &g_p; fg_MayThrow(); } catch (...) { *pp = _pF; } } // B
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
