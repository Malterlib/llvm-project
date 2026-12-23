// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DMibKeepsEntries on a parameter: what a function does to the entries of a container it declares that it keeps. W: reported; C: clean.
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

void a01(KEEPS CM &_m) { CM l; fg_Swp(_m, l); } // W an undeclared swap
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a02(KEEPS CM &_m) { std::swap(_m, g_M); } // W std::swap
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is swapped here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a03(KEEPS CM &_m) { CM l(static_cast<CM &&>(_m)); (void)l; } // W a cast to an rvalue
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is moved from here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a04(KEEPS CM &_m) { fg_RR(std::move(_m)); } // W moved into a call
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is moved from here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a05(KEEPS CM &_m) { fg_ByV(_m); } // W  a copy by value
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a06(KEEPS CM &_m) { fg_ByV(std::move(_m)); } // W moved by value
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is moved from here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a07(KEEPS CM &_m) { fg_Und(&_m); } // W as void
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is converted here (BitCast) (names rule N1f) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a08(KEEPS CM &_m) { fg_Var(&_m); } // W to an ellipsis
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a09(KEEPS CM &_m) { g_pfX(_m); } // W by a function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a10(KEEPS CM &_m) { CM *p = &_m; fg_Pp(&p); } // W by a pointer to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_Pp', w{{.*}}
void a11(KEEPS CM &_m) { fg_PhE(_m); } // W to one declared to lose entries in Destroy
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a12(KEEPS CM &_m) { fg_PhD(_m); } // W to a phase function that may
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'fg_PhD' runs only in the Destroy phase of the actor, but is used here in 'a12', which can run outside of it; use it only from a function of{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a13(KEEPS CM &_m) { fg_Rem(_m); } // W to one declared to remove
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses entries to 'fg_Rem' here (names rule N1a) [malterlib-ac{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a14(KEEPS CM &_m) { { CTake t(_m); } } // W a guard
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a15(KEEPS CM &_m) { CTk2 t(_m); } // W an undeclared constructor
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a16(KEEPS CM &_m) { fg_KeA(_m); } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a17(KEEPS CM &_m) { fg_NgM(_m); } // W DMibNotGivenBack says nothing of the entries
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_NgM', {{.*}}
void a18(KEEPS CM &_m) { CFr o; o.f_On(_m); } // C a member function that is declared the same
void a19(KEEPS CM &_m) { COwn o{&_m}; o.m_pM->f_Clear(); } // W through an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here into the member 'm_pM', which doesn't declare {{.*}}
void a20(KEEPS CM &_m) { COwn o; o.m_pM = &_m; g_pM = o.m_pM; } // W through a member of a local
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a21(KEEPS CM &_m) { reinterpret_cast<CDm &>(_m).f_Clear(); } // W by a cast
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is cast here (names rule N1f) [malterlib-actor-phase]
void a22(KEEPS CM &_m) { static_cast<CDm &>(_m).f_Clear(); } // W by a derived class
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a23(KEEPS CM const &_m) { const_cast<CM &>(_m).f_Clear(); } // W const taken away
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a24(KEEPS CM const &_m) { fg_X(const_cast<CM &>(_m)); } // W the same, given
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_X', wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a25(KEEPS CM &_m) { auto i = _m.f_GetIterator(); fg_ItX(i); } // W an iterator given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:62: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is copied here, an iterator or view of it, into '_i', which d{{.*}}
void a26(KEEPS CM &_m) { fg_ItV(_m.f_GetIterator()); } // W an iterator by value
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a27(KEEPS CM &_m) { for (auto i = _m.f_GetIterator(); i;) { if (i->m_V) i.f_Remove(); else ++i; } } // W a loop that removes
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void a28(KEEPS CM &_m) { _m.f_Entries().f_GetIterator().f_Remove(); } // W by its entries
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void a29(KEEPS CM &_m) { for (auto &e : _m) (&e)->~CE(); } // W an entry ended
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a30(KEEPS CM &_m) { new (&*_m.f_FindEqual(1)) CE(); } // W made again in its place
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a31(KEEPS CM &_m) { delete _m.f_FindEqual(1); } // W an entry deleted
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but an entry of it is ended by this use (names rule N1a) [malterlib-{{.*}}
void a32(KEEPS CM &_m) { g_fn = [&_m] { _m.f_Clear(); }; } // W a closure kept
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a33(KEEPS CM &_m) { g_fn = [p = &_m] { p->f_FindEqual(1); }; } // W its address in one that is kept
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but a local that refers to it is captured here by a closure that can{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a34(KEEPS CM &_m) { auto l = [&](CM &r) { r.f_Clear(); }; l(_m); } // W the parameter of a closure
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a35(KEEPS CM &_m) { [](auto &r) { r.f_Remove(1); }(_m); } // W a generic one
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void a36(KEEPS CM &_m) { [&] { [&] { _m.f_Clear(); }(); }(); } // W one in one
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a37(KEEPS CM &_m) { ^{ (void)&_m; }(); } // W  a block that reads
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is stored here where the body doesn't follow it,, which doesn{{.*}}
void a38(KEEPS CM &_m) { ({ &_m; })->f_Clear(); } // W a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a39(KEEPS CM &_m) { (fg_B() ? _m : g_M).f_Clear(); } // W chosen
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a40(KEEPS CM &_m) { auto &r = fg_B() ? _m : g_M; r = CM(); } // W a chosen name assigned
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is assigned here (names rule N1e) [malterlib-actor-phase]
void a41(KEEPS CM &_m) { (_m.*&CM::f_Clear)(); } // W a member pointer
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a42(KEEPS CM &_m) { asm volatile("" :: "r"(&_m) : "memory"); } // W asm
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it leaves here what the names rule follows (names rule N1f) [mal{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a43(KEEPS CM &_m) { throw &_m; } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a44(KEEPS CM &_m) { static CM &s_r = _m; (void)s_r; } // W a static name
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a45(KEEPS CM &_m) { _m = _m; } // W itself
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is assigned here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:31: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a46(KEEPS CM &_m) { _m[1] = CE(); } // W added by an assignment
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
void a47(KEEPS CM &_m) { if (auto *p = _m.f_FindEqual(1)) *p = CE(); } // C ? an entry replaced in its place
void a48(KEEPS CM &_m) { __builtin_memset((void *)&_m, 0, sizeof(_m)); } // W bytes
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is converted here (BitCast) (names rule N1f) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
void a49(KEEPS CM &_m) { try { _m.f_FindEqual(1); } catch (...) { _m.f_Clear(); } } // W in a handler
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a50(KEEPS CM &_m) { goto x; x: _m.f_Clear(); } // W a label
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a51(KEEPS CM &_m) { if (fg_B()) return; else _m.f_Clear(); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void a52(KEEPS CM &_m) { using R = CM &; R(_m).f_Clear(); } // W a functional cast
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void b01(KEEPS CDm &_m) { _m.f_Clear(); } // W a class derived from a container
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void b02(KEEPS CHas &_h) { _h.m_M.f_Clear(); } // W ? a member of what it is given: a stated limit
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_h' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CHas &' is no reference or pointer to a container{{.*}}
void b03(KEEPS CM *&_p) { _p->f_Clear(); } // W ? a reference to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_p' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CM *&' (aka 'TCMap<int, CE> *&') is no reference {{.*}}
void b04(KEEPS CIt &_i) { _i.f_Remove(); } // W ? an iterator
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_i' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
void b05(KEEPS CM::CEntries _e) { _e.f_GetIterator().f_Remove(); } // W ? a view by value
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_e' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CM::CEntries' is no reference or pointer to a con{{.*}}
void b06(KEEPS CE (&_a)[4]) { _a[0].~CE(); } // W ? an array
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_a' is declared to keep the entries of the container it is given (DMibKeepsEntries), but 'CE (&)[4]' is no reference or pointer to a contai{{.*}}
CM r01(KEEPS CM &_m) { return std::move(_m); } // W moved into its own result
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is moved from here (names rule N1e) [malterlib-actor-phase]
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
CM &r02(KEEPS CM &_m) { return _m; } // C ? the container itself
CM r03(KEEPS CM &_m) { return _m; } // C a copy
CM r04(KEEPS CM &&_m) { return _m; } // W ? an rvalue reference returned: moved by the language
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it is moved from here (names rule N1e) [malterlib-actor-phase]
auto r05(KEEPS CM &_m) { return [&_m] { _m.f_Clear(); }; } // W a closure given back that clears
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
auto r06(KEEPS CM &_m) { return [&_m] { return _m.f_FindEqual(1); }; } // W one that reads, given back
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
CIt r07(KEEPS CM &_m) { return _m.f_GetIterator(); } // C
struct CCt { CM &m_r; CCt(KEEPS CM &_m) : m_r(_m) { } }; // W a constructor keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
struct CCt2 { CE m_E; CCt2(KEEPS CM &_m) : m_E(*_m.f_FindEqual(1)) { } }; // W a constructor copies an entry in its initializer
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
struct CCt3 { int m_n; CCt3(KEEPS CM &_m) : m_n(0) { _m.f_Clear(); } }; // W a constructor clears
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
inline auto g_lam = [](KEEPS CM &_m) { _m.f_Clear(); }; // W a closure whose parameter is declared
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
inline auto g_lam2 = [](KEEPS CM &_m) { g_E = *_m.f_FindEqual(1); }; // W the same, content
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
inline void lam3() { auto l = [](KEEPS CM &_m) { g_E = *_m.f_FindEqual(1); }; l(g_M); } // W in a function
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
TCUnsafeFuture<int> co1(KEEPS CM &_m) { _m.f_Clear(); co_return 0; } // W a coroutine
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
TCUnsafeFuture<int> co2(KEEPS CM &_m) { co_await fg_Co(); _m.f_Clear(); co_return 0; } // W after a suspension
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
TCUnsafeFuture<int> co3(KEEPS CM &_m) { CE e = *_m.f_FindEqual(1); co_await fg_Co(); (void)e; co_return 0; } // C in its frame
void late1(CM &_m); void late1(KEEPS CM &_m) { _m.f_Clear(); } // W the word on a later declaration only
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void late2(KEEPS CM &_m); void late2(CM &_m) { _m.f_Clear(); } // W the word on the first only
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
struct CB9 { virtual void f(KEEPS CM &_m); }; struct CD9 : CB9 { void f(CM &_m) override { _m.f_Clear(); } }; // W an override that says nothing
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
template <typename C> void tp1(KEEPS C &_c) { _c.f_Clear(); } template void tp1<CM>(CM &); // W an explicit instantiation
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
template <typename C> void tp2(KEEPS C &_c) { _c.f_Clear(); } // C never instantiated
template <typename... C> void tp3(KEEPS C &... _c) { (_c.f_Clear(), ...); } inline void utp3() { tp3(g_M, g_M); } // W a pack
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: '_c' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
void two(KEEPS CM &_a, CM &_b) { _b.f_Clear(); } // C the other one
void two2(KEEPS CM &_a, KEEPS CM &_b) { _b[1]; } // W the second
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_b' is declared to keep its entries where they are (DMibKeepsEntries), but it can get one more by 'operator[]' here; look it up by a functi{{.*}}
void dft(KEEPS CM &_m, CE *_p = nullptr) try { fg_Thr(); } catch (...) { _m.f_Clear(); } // W a function try
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
struct CSt { static void s(KEEPS CM &_m) { _m.f_Clear(); } friend void fr(KEEPS CM &_m) { _m.f_Clear(); } CSt &operator << (KEEPS CM &_m) { _m.f_Clear(); return *this; } }; // W static, friend, operator
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:141: warning: '_m' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
