// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 2 (F1, the fourth engine audit's var/a1e2.cpp): a closure that isn't called in place leaves with
// everything it captures by reference, where it is made; only a lambda called in place is followed (CONTRACTS.md §2.5.0
// after the fourth audit). Every report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Attack 1(e) continued: callees that keep a closure by their body.
using namespace NMib::NConcurrency;
using NMib::NFunction::TCFunction;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
using FV = TCFunction<void ()>;
FV g_fStored;
template <typename F> struct TCWrap { F m_f; };
template <typename F> TCWrap<F> fg_Wrap(F &&_f) { return {static_cast<F &&>(_f)}; }
TCWrap<FV> *g_pW;
void fg_StorePlain(FV &&_f) { g_fStored = static_cast<FV &&>(_f); }
template <typename F> void fg_Inner(F &&_f) { fg_StorePlain(FV(static_cast<F &&>(_f))); }
struct CList { template <typename F> void f_Add(F &&_f) { m_f = FV(static_cast<F &&>(_f)); } FV m_f; };
CList g_List;
template <typename F> void fg_New(F &&_f) { (void)new FV(static_cast<F &&>(_f)); }
template <typename F> int fg_AsInt(F &&_f) { static F *s_p = &_f; return 0; }
auto w1(DMibStaticStorage int const *_p) { return fg_Wrap([&] { fg_Need(_p); }); } // B result holds the closure, returned
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void w2(DMibStaticStorage int const *_p) { auto w = fg_Wrap([&] { fg_Need(_p); }); g_pW = new TCWrap<FV>{FV(w.m_f)}; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void w3(DMibStaticStorage int const *_p) { fg_Inner([&] { fg_Need(_p); }); } // B template forwards into a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void w4(DMibStaticStorage int const *_p) { g_List.f_Add([&] { fg_Need(_p); }); } // B member template keeps
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:58: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void w5(DMibStaticStorage int const *_p) { fg_New([&] { fg_Need(_p); }); } // B kept on the heap
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void w6(DMibStaticStorage int const *_p) { (void)fg_AsInt([&] { fg_Need(_p); }); } // B address of the parameter kept in a static
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:60: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
template <typename F> void fg_Twice(F &&_f) { static FV s_f; s_f(); s_f = FV(_f); } // runs the closure kept from the PREVIOUS call
void w7(DMibStaticStorage int const *_p) { fg_Twice([&] { fg_Need(_p); }); } // B second call runs the first call's closure
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
