// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibKeepsEntries on a parameter, its body: PLACE and CONTENT, form by form (the body check's brief). W: reported; C: clean. A
// member function's own word (c_mem, c_mem2) isn't checked yet.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
namespace std { template <typename T> struct remove_reference { using type = T; }; template <typename T> struct remove_reference<T &> { using type = T; }; template <typename T> struct remove_reference<T &&> { using type = T; }; template <typename T> constexpr typename remove_reference<T>::type &&move(T &&_v) noexcept { return static_cast<typename remove_reference<T>::type &&>(_v); } }
template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
using namespace NMib::NContainer; struct CE { int m_V; int *m_p; }; using CM = TCMap<int, CE>; using CV = TCVector<CE>; inline CM g_M; inline CE g_E; inline int g_n; inline CE *g_pE; template <typename F> void fg_RunB(DMibRunsGivenFunctionBeforeCompletion F &&_f); void fg_Take(CE &&_e); void fg_TakeC(CE const &_e); void fg_X(CM &_m); void fg_KE(DMibKeepsEntries CM &_m); void fg_XE(CE &_e);
inline CM *g_pM;
static void c_clear(DMibKeepsEntries CM &_m, CE &_o) { _m.f_Clear(); } // W place c_clear 
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
static void c_remove(DMibKeepsEntries CM &_m, CE &_o) { _m.f_Remove(1); } // W place c_remove 
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
static void c_assign(DMibKeepsEntries CM &_m, CE &_o) { _m = CM(); } // W place c_assign 
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is assigned here (names rule N1e) [malterlib-actor-phase]
static void c_from(DMibKeepsEntries CM &_m, CE &_o) { CM l = std::move(_m); (void)l; } // W place c_from 
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is moved from here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:72: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_give(DMibKeepsEntries CM &_m, CE &_o) { fg_X(_m); } // W place c_give 
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_giveke(DMibKeepsEntries CM &_m, CE &_o) { fg_KE(_m); } // C c_giveke 
static void c_add(DMibKeepsEntries CM &_m, CE &_o) { _m[1]; } // W it can add one: `_m[1]` of a map adds what it does not find
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
static void c_keepaddr(DMibKeepsEntries CM &_m, CE &_o) { g_pM = &_m; } // W place c_keepaddr 
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_end(DMibKeepsEntries CM &_m, CE &_o) { _m.~CM(); } // W place c_end 
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is ended here (names rule N1e) [malterlib-actor-phase]
static void c_lam(DMibKeepsEntries CM &_m, CE &_o) { [&] { _m.f_Clear(); }(); } // W place c_lam 
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
static void c_lamrun(DMibKeepsEntries CM &_m, CE &_o) { fg_Run([&] { _m.f_Clear(); }); } // W place c_lamrun 
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
static void c_copyout(DMibKeepsEntries CM &_m, CE &_o) { g_E = _m[1]; } // W content c_copyout 
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_num(DMibKeepsEntries CM &_m, CE &_o) { g_n = _m[1].m_V; } // W content c_num 
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
static void c_moveout(DMibKeepsEntries CM &_m, CE &_o) { g_E = std::move(_m[1]); } // W content c_moveout 
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_whole(DMibKeepsEntries CM &_m, CE &_o) { g_M = _m; } // W content c_whole 
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_out(DMibKeepsEntries CM &_m, CE &_o) { _o = _m[1]; } // W content, an out parameter c_out 
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_run(DMibKeepsEntries CM &_m, CE &_o) { fg_Run([&] { return _m[1].m_V; }); } // W it can add one: `_m[1]` of a map adds what it does not find
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
static void c_loc(DMibKeepsEntries CM &_m, CE &_o) { int n = _m[1].m_V; (void)n; } // W it can add one: `_m[1]` of a map adds what it does not find
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
static void c_locout(DMibKeepsEntries CM &_m, CE &_o) { CE l = _m[1]; g_E = l; } // W content c_locout 
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_addr(DMibKeepsEntries CM &_m, CE &_o) { g_pE = &_m[1]; } // W content or a view c_addr 
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_swap(DMibKeepsEntries CM &_m, CE &_o) { CE t = _m[1]; _m[1] = _m[2]; _m[2] = t; } // W content c_swap 
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:77: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:84: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
static void c_given(DMibKeepsEntries CM &_m, CE &_o) { fg_Take(std::move(_m[1])); } // W content c_given 
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static void c_xe(DMibKeepsEntries CM &_m, CE &_o) { fg_XE(_m[1]); } // W content c_xe 
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
static CE c_res(DMibKeepsEntries CM &_m) { return _m[1]; } // W it can add one: `_m[1]` of a map adds what it does not find
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
static int c_resn(DMibKeepsEntries CM &_m) { return _m[1].m_V; } // W it can add one: `_m[1]` of a map adds what it does not find
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
static CE c_resm(DMibKeepsEntries CM &_m) { return std::move(_m[1]); } // W it can add one: `_m[1]` of a map adds what it does not find
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
template <typename F> void c_fn(DMibKeepsEntries CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f(_m[1]); } inline void u_fn() { c_fn(g_M, [](CE &) {}); } // W it can add one: `_m[1]` of a map adds what it does not find
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
static void c_ptr(DMibKeepsEntries CM *_m) { _m->f_Clear(); } // W place c_ptr 
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
struct CMem { CM m_M; DMibKeepsEntries void f() { m_M.f_Clear(); } }; // C missed: a member function is not held to it yet
struct CMem2 { CM m_M; DMibKeepsEntries void f() { g_E = m_M[1]; } }; // C missed: the same
