// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries on a parameter: what gets out of an entry of such a container. W: reported; C: clean.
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
#include "malterlib-not-given-back.h"
namespace std { template <typename T> void swap(T &, T &) noexcept; } inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
using CIt = CM::CIterator; struct CDm : CM { int m_x; }; struct CHas { CM m_M; CE m_E; }; struct COwn { CM *m_pM; CE *m_pE; }; inline CDm g_D; void fg_Und(void *_p); void fg_ItX(CIt &_i); void fg_ItV(CIt _i); void fg_ItR(DMibRemovesEntries CIt &_i); void fg_PhE(DMibActorEntries(Destroy) CM &_m); DMibActorPhase(Destroy) void fg_PhD(DMibActorEntries(Destroy) CM &_m); void fg_Rem(DMibRemovesEntries CM &_m); void fg_Var(...); template <typename T> void fg_Swp(T &_a, T &_b); void fg_Pp(CM **_pp); void fg_RR(CM &&_m); void fg_ByV(CM _m); extern void (*g_pfX)(CM &); struct CTake { CM &m_r; CTake(CM &_m) : m_r(_m) { } ~CTake() { m_r.f_Clear(); } }; struct CTk2 { CTk2(CM &_m); }; void fg_KeA(DMibKeepsArgument CM &_m); void fg_NgM(DMibNotGivenBack CM &_m); struct CFr { void f_On(KEEPS CM &_m); void f_K() ; }; template <typename T> struct TFn { template <typename F> TFn(F); T *m_p; void operator () () const; }; inline NMib::NFunction::TCFunction<void ()> g_fn; TCUnsafeFuture<int> fg_Co(); void fg_El(CE *_p); void fg_ElC(CE const *_p); void fg_StoreC(CE const &_e); inline void fg_StoreB(CE const &_e) { g_E = _e; } struct CKeyT { int *m_p; bool operator < (CKeyT const &) const; }; using CKM = TCMap<CKeyT, int>; inline CKeyT g_K; struct CPub { int m_V; int *m_p; void f_Put() const { g_pn = m_p; } CE f_Cp() const; int *f_P() const { return m_p; } CPub &operator = (CPub const &); CPub(CPub const &); CPub(); }; using CPm = TCMap<int, CPub>; inline CPub g_Pu;
struct CVirt { virtual void f_V(KEEPS CM &_m); void f_L(CM &_m); }; struct CAbs { int m_a[4]; }; struct CFunc { NMib::NFunction::TCFunction<void ()> m_f; }; using CFm = TCMap<int, CFunc>; inline NMib::NFunction::TCFunction<void ()> g_f2; struct CNumP { double m_d; short m_s; bool m_b; char m_c[16]; }; using CNm = TCMap<int, CNumP>; inline CNumP g_N; union UU { CE *a; unsigned long b; }; template <typename T> T *fg_AddrOf(T &); extern CE g_aE[4]; struct CGl { CE *m_p; CGl(CE &_e); }; struct CGc { CE m_E; CGc(CE const &_e) : m_E(_e) { } }; inline CGc *g_pGc; void fg_Thr(); struct CCb { void f_Go(CE &_e); int f_Rd(CE const &_e) const; }; inline CCb g_Cb;

void c01(KEEPS CM &_m) { CE &r = *_m.f_FindEqual(1); g_E = r; } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c02(KEEPS CM &_m) { CE *p = _m.f_FindEqual(1); g_E = *p; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c03(KEEPS CM &_m) { CE l; l = *_m.f_FindEqual(1); g_E = l; } // W assigned to a local, on
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c04(KEEPS CM &_m) { CE a[2]; a[0] = *_m.f_FindEqual(1); g_aE[0] = a[0]; } // W through an array
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c05(KEEPS CM &_m) { COwn o{nullptr, _m.f_FindEqual(1)}; g_pE = o.m_pE; } // W through an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c06(KEEPS CM &_m) { fg_El(_m.f_FindEqual(1)); } // W its address to an undeclared one
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c07(KEEPS CM &_m) { fg_ElC(_m.f_FindEqual(1)); } // C ? to const, by a pointer
void c08(KEEPS CM &_m) { fg_StoreC(*_m.f_FindEqual(1)); } // C ? to const, no body here
void c09(KEEPS CM &_m) { fg_StoreB(*_m.f_FindEqual(1)); } // W  to const, a body here that stores it
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c10(KEEPS CM &_m) { g_pn = &_m.f_FindEqual(1)->m_V; } // W the address of a member
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c11(KEEPS CM &_m) { g_w = (unsigned long)_m.f_FindEqual(1); } // W its address as a number
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c12(KEEPS CM &_m) { throw *_m.f_FindEqual(1); } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c13(KEEPS CM &_m) { auto l = [&] { return *_m.f_FindEqual(1); }; g_E = l(); } // W through a closure's result
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c14(KEEPS CM &_m) { auto l = [e = *_m.f_FindEqual(1)] { return e; }; g_E = l(); } // W through its capture
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c15(KEEPS CM &_m) { g_fn = [e = *_m.f_FindEqual(1)] { (void)e; }; } // W into a function object that stays
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c16(KEEPS CM &_m) { for (auto &[v, p] : _m) g_pn = p; } // W a binding in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c17(KEEPS CM &_m) { for (auto e : _m) g_V.f_Insert(e); } // W a copy in a loop, into a container
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c18(KEEPS CM &_m) { g_pE = fg_AddrOf(*_m.f_FindEqual(1)); } // W what an undeclared one gives
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c19(KEEPS CM &_m) { g_pGc = new CGc(*_m.f_FindEqual(1)); } // W an object made of it, kept
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c20(KEEPS CM &_m) { CGc l(*_m.f_FindEqual(1)); g_E = l.m_E; } // W an object made of it, out
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c21(KEEPS CM &_m) { g_E = fg_B() ? *_m.f_FindEqual(1) : CE(); } // W chosen
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c22(KEEPS CM &_m) { g_E = (fg_B(), *_m.f_FindEqual(1)); } // W behind a comma
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c23(KEEPS CM &_m) { g_E.m_p = _m.f_FindEqual(1)->m_p; } // W a member of it
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c24(KEEPS CM &_m) { std::swap(g_E, *_m.f_FindEqual(1)); } // W exchanged with a global
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c25(KEEPS CM &_m) { __builtin_memcpy(&g_E, _m.f_FindEqual(1), sizeof(CE)); } // W bytes
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c26(KEEPS CM &_m) { g_Cb.f_Go(*_m.f_FindEqual(1)); } // W to a member function changeably
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c27(KEEPS CM &_m) { g_n = g_Cb.f_Rd(*_m.f_FindEqual(1)); } // C to a const one, a number
void c28(KEEPS CM &_m) { UU u; u.a = _m.f_FindEqual(1); g_w = u.b; } // W through a union
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c29(KEEPS CM &_m) { g_E = CE(*_m.f_FindEqual(1)); } // W a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c30(KEEPS CM &_m) { static CE *s_p; s_p = _m.f_FindEqual(1); } // W a static
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c31(KEEPS CM &_m) { auto i = _m.f_GetIterator(); g_E = *i; } // W by an iterator
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c32(KEEPS CM &_m) { g_n = fg_B() ? _m.f_FindEqual(1)->m_V : 0; } // C a number, chosen
void c33(KEEPS CPm &_m) { _m.f_FindEqual(1)->f_Put(); } // C  its own const function puts it out
void c34(KEEPS CPm &_m) { g_pn = _m.f_FindEqual(1)->f_P(); } // W its const function gives it
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c35(KEEPS CPm &_m) { g_E = _m.f_FindEqual(1)->f_Cp(); } // W its const function gives a copy
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c36(KEEPS CPm &_m) { CPub l(*_m.f_FindEqual(1)); (void)l.m_V; } // C ? a local, a written copy constructor
void c37(KEEPS CPm &_m) { g_Pu = *_m.f_FindEqual(1); } // W a written assignment
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c38(KEEPS CFm &_m) { g_f2 = _m.f_FindEqual(1)->m_f; } // W a function object
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c39(KEEPS CFm &_m) { _m.f_FindEqual(1)->m_f(); } // C  run
void c40(KEEPS CNm &_m) { g_N = *_m.f_FindEqual(1); } // W false: an array of characters can hold an address
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c41(KEEPS CKM &_m) { g_K = *_m.f_FindSmallestKey(); } // W a key
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c42(KEEPS CM &_m) { [&](CE &e) { g_E = e; }(*_m.f_FindEqual(1)); } // W the parameter of a closure
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c43(KEEPS CM &_m) { CM l = _m; g_M = l; } // W a copy of all, on
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c44(KEEPS CM &_m) { CM l = _m; (void)l; } // C a copy of all that stays
void c45(KEEPS CM &_m) { if (auto *p = _m.f_FindEqual(1); p && p->m_V > 3) g_n = 1; } // C tested
void c46(KEEPS CM &_m) { const CE &r = *_m.f_FindEqual(1); g_pE = const_cast<CE *>(&r); } // W a const name, cast
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c47(KEEPS CM &_m) { ^{ g_E = *_m.f_FindEqual(1); }(); } // W in a block
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here where the body doesn't follow it,, which doesn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c48(KEEPS CM &_m) { g_E = ({ *_m.f_FindEqual(1); }); } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c49(KEEPS CM &_m) { __atomic_store_n(&g_pn, _m.f_FindEqual(1)->m_p, 5); } // W a builtin
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c50(KEEPS CM &_m) { new (&g_E) CE(*_m.f_FindEqual(1)); } // W placement
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c51(KEEPS CM &_m) { CE l = *_m.f_FindEqual(1); int *&r = l.m_p; g_pn = r; } // W a name of a member of a local
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c52(KEEPS CM &_m) { CE l = *_m.f_FindEqual(1); l.m_V = 3; *_m.f_FindEqual(1) = l; } // W  back into the same entry
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void c53(KEEPS CM &_m) { *_m.f_FindEqual(1) = g_E; } // C into an entry
void c54(KEEPS CM &_m) { _m.f_FindEqual(1)->m_p = nullptr; } // C a member of an entry set
void c55(KEEPS CM const &_m) { for (auto const &e : _m) g_n += e.m_V; } // C const, numbers
template <typename F> void d01(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { g_pE = &_f(*_m.f_FindEqual(1)); } inline void u01() { d01(g_M, [](CE &e) -> CE & { return e; }); } // W what the given function gives back is kept
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void d02(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { CE l = _f(*_m.f_FindEqual(1)); g_E = l; } inline void u02() { d02(g_M, [](CE &e) -> CE & { return e; }); } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> auto d03(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { return _f(*_m.f_FindEqual(1)); } inline void u03() { d03(g_M, [](CE &e) { return e.m_V; }); } // C its result is this one's
template <typename F> void d04(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { _f(_m); } inline void u04() { d04(g_M, [](CM &m) { m.f_Clear(); }); } // W the CONTAINER given to it changeably
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'operator({{.*}}
template <typename F> void d05(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_Run([&] { _f(*_m.f_FindEqual(1)); }); } inline void u05() { d05(g_M, [](CE &) { }); } // C from a closure run in place
template <typename F> void d06(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_Later([&] { _f(*_m.f_FindEqual(1)); }); } inline void u06() { d06(g_M, [](CE &) { }); } // W from one that can stay
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void d07(KEEPS CM &_m, DMibKeepsArgument F &&_f) { _f(*_m.f_FindEqual(1)); } inline void u07() { d07(g_M, [](CE &) { }); } // W declared to keep it, not to run it
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void d08(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f, F &&_g) { _g(*_m.f_FindEqual(1)); } inline void u08() { auto l = [](CE &) { }; d08(g_M, static_cast<decltype(l) &&>(l), static_cast<decltype(l) &&>(l)); } // W the other one
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void d09(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { auto &g = _f; g(*_m.f_FindEqual(1)); } inline void u09() { d09(g_M, [](CE &) { }); } // W false: another name of what is given isn't followed
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
template <typename F> void d10(KEEPS CM &_m, DMibRunsGivenFunctionInPlace F &&_f) { fg_RunE(_f, *_m.f_FindEqual(1)); } template <typename F> void fg_RunE(DMibRunsGivenFunctionInPlace F &&_f, CE &_e); inline void u10() { d10(g_M, [](CE &) { }); } // W handed on with the entry
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
CE d11(KEEPS CM &_m) { return CE(*_m.f_FindEqual(1)); } // C
CE *d12(KEEPS CM &_m) { return g_pE = _m.f_FindEqual(1); } // W its result, and kept on the way
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
CGc d13(KEEPS CM &_m) { return CGc(*_m.f_FindEqual(1)); } // W false: what a constructor that declares nothing does with it isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
CE const &fg_IdC(CE const &_e); CE const &d14(KEEPS CM &_m) { return fg_IdC(*_m.f_FindEqual(1)); } // C ? through another function
CE d15(KEEPS CM &_m) { auto l = [&] { return *_m.f_FindEqual(1); }; return l(); } // C through a closure
CE &d16(KEEPS CM &_m, CE &_o) { return _o = *_m.f_FindEqual(1); } // W an out parameter, given back
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
struct CTh { CE m_E; CE &f(KEEPS CM &_m) { m_E = *_m.f_FindEqual(1); return m_E; } void g(KEEPS CM &_m) { this->m_E.m_p = _m.f_FindEqual(1)->m_p; } }; // W into this
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:123: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
TCUnsafeFuture<CE> d17(KEEPS CM &_m) { co_return *_m.f_FindEqual(1); } // C its result
TCUnsafeFuture<int> d18(KEEPS CM &_m) { auto l = [&]() -> TCUnsafeFuture<int> { g_E = *_m.f_FindEqual(1); co_return 0; }; co_await l(); co_return 0; } // W in a coroutine closure
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
TCUnsafeFuture<int> d19(KEEPS CM &_m) { auto l = [&]() -> TCUnsafeFuture<int> { co_await fg_Co(); g_n = _m.f_FindEqual(1)->m_V; co_return 0; }; auto G = l(); co_return 0; } // C only a number gets out
