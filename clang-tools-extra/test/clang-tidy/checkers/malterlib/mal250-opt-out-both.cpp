// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -fblocks -I %S/Inputs

// The explicit opt-out, DMibCastsAwayConst on a local reference, answers malterlib-cast-away-const as it answers the names rule of malterlib-actor-phase (R443): the cast is meant, and its reason is outside of the body. W: reported by malterlib-cast-away-const; C: clean by both.
#include "malterlib-async-destroy.h"
#include "malterlib-actor-phase.h"
#define CAST [[clang::annotate("malterlib-casts-away-const")]]
using CM = TCMap<int, int>; struct CRef { CM m_M; int m_n; CM *m_pM; CM &m_rM; CM const *m_pC; CM const &f_List() const; DMibReturnsPart() CM const &f_Part() const { return m_M; } }; struct CRef2 { CM &f_Own(); DMibReturnsPart() CM const &f_Part() const; }; extern CM const g_Const; extern CM const &g_rConst; extern CM const *g_pConst; extern CRef const g_ConstRef; CM const &fg_Get(); CM fg_Make(); void fg_Unconst(CAST CM const &_m); void fg_Read(CM const &_m); struct CSome { int m_a; }; CSome const &fg_Some(); void fg_UnconstS(CAST CSome const &_s); void fg_UnconstP(CAST CSome const *_p);
// Right: the cast is of the reference that says so.
void a00(CRef const &_R) { CAST auto &r = _R.f_List(); const_cast<CM &>(r).f_Clear(); } // C an accessor that declares nothing
void a01(CRef const &_R) { CAST auto &r = _R.f_Part(); const_cast<CM &>(r).f_Clear(); } // C of a const parameter
void a02(CRef &_R) { CAST auto &r = _R.f_Part(); const_cast<CM &>(r).f_Clear(); } // C the object changeable
void a03(CM const &_M) { CAST CM const &r = _M; const_cast<CM &>(r).f_Clear(); } // C a parameter
void a04() { CAST auto &r = fg_Get(); (*const_cast<CM *>(&r)).f_Clear(); } // C by its address
void a05() { CAST auto &r = g_rConst; const_cast<CM &>(r).f_Clear(); } // W a global can be an actor's collection: the word says nothing to either check
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: const is taken away here from what 'g_rConst' refers to, which it may have been given as const; take the const away where it is given its va{{.*}}
void a06() { CAST auto &r = *g_pConst; const_cast<CM &>(r).f_Clear(); } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: const is taken away here from what 'g_pConst' points to, which it may have been given as const; take the const away where it is given its va{{.*}}
void a07() { CAST auto &r = fg_Get(); fg_Unconst(r); } // C given to what is declared to
void a08(bool _b) { CAST auto &r = _b ? fg_Get() : g_rConst; const_cast<CM &>(r).f_Clear(); } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: const is taken away here from what 'fg_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: const is taken away here from what 'g_rConst' refers to, which it may have been given as const; take the const away where it is given its va{{.*}}
void a09() { CAST auto &r = fg_Some(); const_cast<CSome &>(r).m_a = 1; } // C no collection
void a10() { for (int i = 0; i < 2; ++i) { CAST auto &r = fg_Get(); const_cast<CM &>(r).f_Clear(); } } // C each round
void a11() { [&] { CAST auto &r = fg_Get(); const_cast<CM &>(r).f_Clear(); }(); } // C in a closure
// Wrong: what is defined const can't be changed, whatever says so.
void w00() { CAST auto &r = g_Const; const_cast<CM &>(r).f_Clear(); } // W an object that is const
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: const is taken away here from 'g_Const', which is declared const, so changing it through what is made here is undefined; declare it without {{.*}}
void w01() { CM const M; CAST auto &r = M; const_cast<CM &>(r).f_Clear(); } // W a local
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: const is taken away here from 'M', which is declared const, so changing it through what is made here is undefined; declare it without const, or keep the const
void w02() { CAST auto &r = g_ConstRef.m_M; const_cast<CM &>(r).f_Clear(); } // W a part of one
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: const is taken away here from 'g_ConstRef', which is declared const, so changing it through what is made here is undefined; declare it witho{{.*}}
void w03(bool _b) { CAST auto &r = _b ? g_Const : fg_Get(); const_cast<CM &>(r).f_Clear(); } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: const is taken away here from 'g_Const', which is declared const, so changing it through what is made here is undefined; declare it without {{.*}}
// Wrong: another one is cast.
void w10() { CAST auto &r = fg_Get(); fg_Read(r); auto &q = fg_Get(); const_cast<CM &>(q).f_Clear(); const_cast<CM &>(r).f_Clear(); } // W another reference
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: const is taken away here from what 'fg_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is {{.*}}
void w11() { CAST auto &r = fg_Get(); const_cast<CM &>(r).f_Clear(); const_cast<CM &>(fg_Get()).f_Clear(); } // W the call itself
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: const is taken away here from what 'fg_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is {{.*}}
void w12(CRef const &_R) { CAST auto &r = _R; const_cast<CM &>(r.f_List()).f_Clear(); const_cast<CRef &>(r).m_n = 1; } // W reached through it by an accessor that says nothing
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: const is taken away here from what 'f_List' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is {{.*}}
void w13(CRef const &_R) { CAST auto &r = _R; const_cast<CM &>(*r.m_pC).f_Clear(); const_cast<CRef &>(r).m_n = 1; } // W what a pointer in it leads to
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: const is taken away here from what 'm_pC' points to, which it may have been given as const; take the const away where it is given its value,{{.*}}
void w14(CM const &_M) { CAST auto &r = fg_Get(); const_cast<CM &>(r).f_Clear(); const_cast<CM &>(_M).f_Clear(); } // W the parameter
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: const is taken away here from what '_M' refers to, which its callers may give as const; declare '_M' DMibCastsAwayConst so that they give on{{.*}}
void w15() { CAST CM const *const &p = g_pConst; const_cast<CM *>(p)->f_Clear(); } // W a reference to a pointer, which can point elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: const is taken away here from what 'g_pConst' points to, which it may have been given as const; take the const away where it is given its va{{.*}}
void w16() { CAST CM const *p = &fg_Get(); const_cast<CM *>(p)->f_Clear(); } // W a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'p' is declared DMibCastsAwayConst, but a local is checked only where it is given its value by its declaration; declare it a reference or a const pointer
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: const is taken away here from what 'p' points to, which it may have been given as const; take the const away where it is given its value, or{{.*}}
void w17() { CAST static auto &r = fg_Get(); const_cast<CM &>(r).f_Clear(); } // W a static reference
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: const is taken away here from what 'fg_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is {{.*}}
void w18(CM const &_M) { auto &q = _M; CAST auto &r = q; fg_Read(r); const_cast<CM &>(q).f_Clear(); const_cast<CM &>(r).f_Clear(); } // W the one it is bound to
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: const is taken away here from what '_M' refers to, which its callers may give as const; declare '_M' DMibCastsAwayConst so that they give on{{.*}}
void w19() { CAST auto &r = fg_Get(); auto &q = r; const_cast<CM &>(q).f_Clear(); const_cast<CM &>(r).f_Clear(); } // W one that is bound to it
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: const is taken away here from what 'fg_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is {{.*}}
void w20() { CAST auto &r = fg_Some(); auto &q = r; const_cast<CSome &>(q).m_a = 1; const_cast<CSome &>(r).m_a = 1; } // W the same of no collection
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: const is taken away here from what 'fg_Some' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is{{.*}}
void w21() { CAST auto &r = fg_Some(); const_cast<int &>(r.m_a) = 1; const_cast<CSome &>(r).m_a = 1; } // W a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: const is taken away here from what 'fg_Some' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is{{.*}}
void w22() { CAST auto &r = fg_Some(); CSome const *p = &r; const_cast<CSome *>(p)->m_a = 1; const_cast<CSome &>(r).m_a = 1; } // W a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: const is taken away here from what 'fg_Some' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is{{.*}}
void w23() { CAST auto &r = fg_Some(); [&] { auto &q = r; const_cast<CSome &>(q).m_a = 1; }(); const_cast<CSome &>(r).m_a = 1; } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: const is taken away here from what 'r' refers to, which it may have been given as const; take the const away where it is given its value, or{{.*}}
void w24() { CAST auto &r = fg_Some(); fg_UnconstS((&r)[1]); const_cast<CSome &>(r).m_a = 1; } // W the one after it
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_s' of 'fg_UnconstS' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what 'fg_Some' returns, wh{{.*}}
void w25() { CAST auto &r = fg_Some(); auto &q = r; fg_UnconstS(q); const_cast<CSome &>(r).m_a = 1; } // W given, by another name
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_s' of 'fg_UnconstS' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what 'fg_Some' returns, wh{{.*}}
void w26(bool _b) { CAST auto &r = fg_Some(); const_cast<CSome &>(_b ? r : fg_Some()).m_a = 1; const_cast<CSome &>(r).m_a = 1; } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: const is taken away here from what 'fg_Some' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is{{.*}}
// Right, by another name: what it is bound to may be changed.
void c00(CSome &_s) { CAST CSome const &r = _s; auto &q = r; const_cast<CSome &>(q).m_a = 1; const_cast<CSome &>(r).m_a = 1; } // C
void c01(CSome &_s) { CAST CSome const &r = _s; const_cast<int &>(r.m_a) = 1; const_cast<CSome &>(r).m_a = 1; } // C
void c02() { CAST auto &r = fg_Some(); [&] { const_cast<CSome &>(r).m_a = 1; }(); } // C itself, in a closure
void c03() { CAST auto &r = fg_Some(); fg_UnconstP(&r); } // C its address given
