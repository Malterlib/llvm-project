// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibKeepsEntries on a parameter: the function's body is held to it (5.4.7a, 13.1.93). PLACE: no entry is added, removed, moved or
// ended, also not later by other code. CONTENT: nothing that can hold or lead to something gets out of an entry, but into the
// function's own result, or to what it is given to run in place or before its completion (R259, R260, R271). W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer; bool fg_B(); namespace std { template <typename T> struct remove_reference { using type = T; }; template <typename T> struct remove_reference<T &> { using type = T; }; template <typename T> struct remove_reference<T &&> { using type = T; }; template <typename T> constexpr typename remove_reference<T>::type &&move(T &&_v) noexcept { return static_cast<typename remove_reference<T>::type &&>(_v); } }
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
#ifndef DMibUnverified
#define DMibUnverified [[clang::annotate("malterlib-unverified")]]
#endif
#define KEEPS DMibKeepsEntries
struct CE { int m_V; int *m_p; void f_Do(); int f_Get() const; }; using CM = TCMap<int, CE>; using CN = TCMap<int, int>; using CS = TCMap<int, NMib::NStr::CStr>; using CW = TCMap<int, unsigned long>; using CV = TCVector<CE>;
inline CM g_M; inline CE g_E; inline int g_n; inline unsigned long g_w; inline NMib::NStr::CStr g_s; inline CE *g_pE; inline CM *g_pM; inline int *g_pn; inline CV g_V;
template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } template <typename F> void fg_Later(F &&_f) { } void fg_Take(CE &&_e); void fg_TakeC(CE const &_e); void fg_X(CM &_m); void fg_XC(CM const &_m); void fg_KE(KEEPS CM &_m); void fg_XE(CE &_e); void fg_Num(int);
// PLACE.
void p01(KEEPS CM &_m) { _m.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void p02(KEEPS CM &_m) { _m.f_Remove(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void p03(KEEPS CM &_m) { _m = CM(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is assigned here (names rule N1e) [malterlib-actor-phase]
void p04(KEEPS CM &_m) { CM l = std::move(_m); (void)l; } // W moved from
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is moved from here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void p05(KEEPS CM &_m) { fg_X(_m); } // W to what declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void p06(KEEPS CM &_m) { fg_KE(_m); } // C to one that declares the same
void p07(KEEPS CM &_m) { fg_XC(_m); } // C to const
void p08(KEEPS CM &_m) { _m[1]; } // W it can add one
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
void p09(KEEPS CM &_m) { _m.f_FindEqual(1); } // C
void p10(KEEPS CM &_m) { g_pM = &_m; } // W its address is kept
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void p11(KEEPS CM &_m) { _m.~CM(); } // W ended
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is ended here (names rule N1e) [malterlib-actor-phase]
void p12(KEEPS CM &_m) { [&] { _m.f_Clear(); }(); } // W in a closure that is called
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void p13(KEEPS CM &_m) { fg_Run([&] { _m.f_Clear(); }); } // W in one run in place
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void p14(KEEPS CM &_m) { fg_Later([&] { _m.f_FindEqual(1); }); } // W in one that can stay
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void p15(KEEPS CM &_m) { auto l = [&] { _m.f_Clear(); }; l(); } // W by its name
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void p16(KEEPS CM &_m) { CM &r = _m; r.f_Clear(); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void p17(KEEPS CM &_m) { CM *p = &_m; p->f_Remove(1); } // W by its address
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void p18(KEEPS CM *_p) { _p->f_Clear(); } // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void p19(KEEPS CM *_p) { _p->f_FindEqual(1); } // C
void p20(KEEPS CM &_m) { for (auto i = _m.f_GetIterator(); i; ++i) i->f_Get(); } // C
void p21(KEEPS CM &_m) { auto i = _m.f_GetIterator(); i.f_Remove(); } // W by an iterator
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void p22(KEEPS CM &_m) { for (auto &e : _m) g_n += e.m_V; } // C a loop that reads
void p23(KEEPS CV &_v) { _v.f_Insert(CE()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Insert' here (names rule N1a) [m{{.*}}
void p24(KEEPS CV &_v) { _v.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void p25(KEEPS CV &_v) { _v[0].m_V = 1; } // C the entry stays, what it is can change
template <typename C> void pt(KEEPS C &&_c) { _c.f_Clear(); } void p26() { pt(g_M); } // W in what is made of a template
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
DMibUnverified void p27(KEEPS CM &_m) { fg_X(_m); } // C nothing verifies it: the reason is written there
void p28(CM &_m) { _m.f_Clear(); } // C declares nothing
// CONTENT.
void c01(KEEPS CM &_m) { g_E = *_m.f_FindEqual(1); } // W copied to a global
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c02(KEEPS CM &_m) { g_n = _m.f_FindEqual(1)->m_V; } // C a number leads nowhere [R271]
void c03(KEEPS CM &_m) { g_E = std::move(*_m.f_FindEqual(1)); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c04(KEEPS CM &_m) { g_M = _m; } // W all of them
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c05(KEEPS CM &_m, CE &_o) { _o = *_m.f_FindEqual(1); } // W to an out parameter
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c06(KEEPS CM &_m) { CE l = *_m.f_FindEqual(1); (void)l.m_V; } // C a local that stays
void c07(KEEPS CM &_m) { CE l = *_m.f_FindEqual(1); g_E = l; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c08(KEEPS CM &_m) { g_pE = _m.f_FindEqual(1); } // W the address of one
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c09(KEEPS CM &_m) { CE t = *_m.f_FindEqual(1); *_m.f_FindEqual(1) = *_m.f_FindEqual(2); *_m.f_FindEqual(2) = t; } // W exchanged
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c10(KEEPS CM &_m) { fg_Take(std::move(*_m.f_FindEqual(1))); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c11(KEEPS CM &_m) { fg_XE(*_m.f_FindEqual(1)); } // W given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c12(KEEPS CM &_m) { fg_TakeC(*_m.f_FindEqual(1)); } // C to const
CE c13(KEEPS CM &_m) { return *_m.f_FindEqual(1); } // C its own result
CE &c14(KEEPS CM &_m) { return *_m.f_FindEqual(1); } // C
CE *c15(KEEPS CM &_m) { CE *p = _m.f_FindEqual(1); return p; } // C
CE c16(KEEPS CM &_m) { return std::move(*_m.f_FindEqual(1)); } // C
int c17(KEEPS CM &_m) { return _m.f_FindEqual(1)->m_V; } // C
template <typename F> void cf(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f(*_m.f_FindEqual(1)); } void c18() { cf(g_M, [](CE &_e) { g_E = _e; }); } // C what it is given to run: judged there
template <typename F> void cg(KEEPS CM &_m, F &&_f) { _f(*_m.f_FindEqual(1)); } void fg_Fp(CE &); void c19() { cg(g_M, fg_Fp); } // W it isn't declared to run it
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void ch(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { for (auto &e : _m) _f(e); } void c20() { ch(g_M, [](CE &) {}); } // C in a loop
void c21(KEEPS CM &_m) { g_pn = _m.f_FindEqual(1)->m_p; } // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c22(KEEPS CN &_m) { g_n = *_m.f_FindEqual(1); } // C a number
void c23(KEEPS CS &_m) { g_s = *_m.f_FindEqual(1); } // C a text
void c24(KEEPS CW &_m) { g_w = *_m.f_FindEqual(1); } // W as wide as an address
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c25(KEEPS CM &_m) { static CE s = *_m.f_FindEqual(1); (void)s; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c26(KEEPS CM &_m) { fg_Later([e = *_m.f_FindEqual(1)] { (void)e.m_V; }); } // W in a closure that stays
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c27(KEEPS CM &_m) { fg_Run([&] { g_E = *_m.f_FindEqual(1); }); } // W in one run in place
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c28(KEEPS CM &_m) { fg_Run([&] { return *_m.f_FindEqual(1); }); } // W a closure's result isn't this function's
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c29(KEEPS CM &_m) { g_V.f_Insert(*_m.f_FindEqual(1)); } // W into another container
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c30(KEEPS CM &_m) { _m.f_FindEqual(1)->f_Do(); } // W its own function can hand it on
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c31(KEEPS CM &_m) { fg_Num(_m.f_FindEqual(1)->f_Get()); } // C const
void c32(KEEPS CM &_m) { if (_m.f_FindEqual(1) == _m.f_FindEqual(2)) g_n = 1; } // C compared
void c33(KEEPS CM const &_m) { g_E = *_m.f_FindEqual(1); } // W to const too
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c34(KEEPS CM &_m) { for (auto &e : _m) g_E = e; } // W in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c35(KEEPS CM &_m) { auto &[v, p] = *_m.f_FindEqual(1); g_pn = p; } // W by a binding
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
struct CO { CE m_E; void c36(KEEPS CM &_m) { m_E = *_m.f_FindEqual(1); } }; // W into the object
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c37(KEEPS CM *_p) { g_E = *_p->f_FindEqual(1); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c38(KEEPS CV &_v) { fg_Later([p = &_v[0]] { (void)p; }); } // W the address of one in a closure that can stay
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c39(KEEPS CM &_m) { fg_Later([p = _m.f_FindEqual(1)] { (void)p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c40(KEEPS CV &_v) { fg_Run([p = &_v[0]] { g_n = p->m_V; }); } // C in one run in place
void c41(KEEPS CV &_v) { auto &e = _v[0]; fg_Later([&e] { (void)e; }); } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_v' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c42(KEEPS CV &_v) { auto l = [p = &_v[0]] { (void)p; }; l(); } // C called here
