// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 2 (F1, the fourth engine audit's var/a1e.cpp): a closure that isn't called in place leaves with
// everything it captures by reference, where it is made; only a lambda called in place is followed (CONTRACTS.md §2.5.0
// after the fourth audit). Every report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Attack 1(e): closures capturing an annotated declaration by reference, given to callees that keep it without saying so.
using namespace NMib::NConcurrency;
using NMib::NFunction::TCFunction;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
void fg_Need(DMibStaticStorage int const *_p);
using FV = TCFunction<void ()>;
FV g_fStored;
// a non-template callee storing its parameter (the lie of the default contract)
void fg_Store(FV const &_f) { g_fStored = _f; }
void fg_StoreDecl(FV const &_f);
template <typename F> void fg_StoreT(F &&_f) { g_fStored = FV(static_cast<F &&>(_f)); }
template <typename F> void fg_StoreTC(F const &_f) { g_fStored = FV(_f); }
template <typename ...F> void fg_StoreV(F &&..._f) { ((g_fStored = FV(static_cast<F &&>(_f))), ...); }
template <typename F> void fg_CallNow(F &&_f) { _f(); }
struct CHolder { FV m_f; template <typename F> CHolder(F &&_f) : m_f(static_cast<F &&>(_f)) {} CHolder() = default; void operator <<(FV const &_f) { m_f = _f; } };
CHolder g_Holder;
void *g_pAny;
template <typename F> void fg_StoreAddr(F &_f) { g_pAny = &_f; }
void e1(DMibStaticStorage int const *_p) { fg_Store([&] { fg_Need(_p); }); } // B non-template callee keeps it (converted to FV first: a kept type)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e2(DMibStaticStorage int const *_p) { fg_StoreDecl([&] { fg_Need(_p); }); } // B declaration only
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e3(DMibStaticStorage int const *_p) { fg_StoreT([&] { fg_Need(_p); }); } // B template keeps it (lit says C)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e4(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; fg_StoreTC(l); } // B by const ref
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e5(DMibStaticStorage int const *_p) { fg_StoreV([&] { fg_Need(_p); }, [] {}); } // B variadic
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e6(DMibStaticStorage int const *_p) { CHolder h([&] { fg_Need(_p); }); g_Holder = h; } // B constructor keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e7(DMibStaticStorage int const *_p) { g_Holder << [&] { fg_Need(_p); }; } // B operator
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e8(DMibStaticStorage int const *_p, bool _b) { auto l1 = [&] { fg_Need(_p); }; auto l2 = [&] { fg_Need(_p); }; fg_CallNow(l1); fg_StoreT(l2); (void)_b; } // B two closures, one kept
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:128: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-6]]:143: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e9(DMibStaticStorage int const *_p, bool _b) { auto l = [&] { fg_Need(_p); }; fg_CallNow(_b ? l : l); fg_StoreT(_b ? l : l); } // B conditional
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:118: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e10(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; fg_StoreAddr(l); } // B address of the closure kept
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:89: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e11(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; FV f = l; g_fStored = f; } // B into TCFunction local then global
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e12(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; static decltype(l) *s_pL; s_pL = &l; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:109: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// a local that holds a view, captured by reference (audit-3 fix: the capture carries out what the variable holds)
void e13(int const *_pF) { int const **pp = &g_p; fg_StoreT([&] { *pp = _pF; }); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e14(int const *_pF) { int const **pp = &g_p; fg_CallNow([&] { *pp = _pF; }); } // B written in the closure root
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void e15(int const *_pF) { int const **pp = &g_p; fg_Store([&] { (void)pp; }); (void)_pF; } // B? view leaves into a kept closure (by reference to pp)
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// the annotated local captured by reference and kept
void e16() { DMibStaticStorage int const *p = &gc_X; fg_StoreT([&] { fg_Need(p); }); } // B dead local read later
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
void e17() { DMibStaticStorage int const *p = &gc_X; fg_Store([&] { fg_Need(p); }); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wher{{.*}}
struct CM { DMibStaticStorage int const *m_p = &gc_X; void f(int const *_pF) { fg_StoreT([this, _pF] { m_p = _pF; }); } }; // B written in closure root
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void e18(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; auto l2 = l; fg_StoreT(l2); } // B copy of the closure kept
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e19(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; fg_StoreT(NMib::fg_Move(l)); } // B moved into keeper
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e20(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; auto w = [l] { l(); }; fg_StoreT(w); } // B wrapped by copy
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:109: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void e21(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; auto w = [&l] { l(); }; fg_StoreT(w); } // B wrapped by reference
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
