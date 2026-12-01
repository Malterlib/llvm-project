// RUN: %check_clang_tidy -std=c++26-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs


// Assignment 22 item 4 (CONTRACTS.md §2.5.0, after the ninth audit, F4): an instantiated function is never "a dependent
// body". A pack-indexing expression (C++26) in an instantiation is lowered as what it selects (the pack's pattern,
// which the instantiation keeps, isn't evaluated); an expression clang leaves depending on a template parameter in a
// definition that isn't a template's pattern refuses the function, with the warning. The ninth audit's var/s26.cpp to
// s30.cpp.
#include "malterlib-actor-phase.h"
#include <utility>
#include <initializer_list>
using namespace NMib::NConcurrency;
namespace std
{
	template <class T> constexpr T const &as_const(T &_t) noexcept { return _t; }
	template <class T, class U = T> T exchange(T &_o, U &&_n) { T Old = std::move(_o); _o = std::forward<U>(_n); return Old; }
	template <class T> constexpr T *addressof(T &_r) noexcept { return __builtin_addressof(_r); }
	template <class T> constexpr T *launder(T *_p) noexcept { return __builtin_launder(_p); }
}
inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
extern "C" int setjmp(void *) __attribute__((returns_twice));
typedef long JB[48];
typedef char const *TV;
inline constexpr char gc_C = 'x';
inline constexpr char gc_Arr[4] = "abc";
struct CSX { char m_c; char m_d; };
inline CSX g_SX;
DMibStaticStorage TV g_p = &gc_C;
DMibStaticStorage TV g_p2 = &gc_C;
TV g_q = &gc_C;
thread_local char t_TL = 0;
struct CS { DMibStaticStorage TV m_p = &gc_C; TV m_q = &gc_C; };
CS g_aS[2];
CS &fg_GetS();
void fg_Need(DMibStaticStorage TV _p);
int fg_NeedI(DMibStaticStorage TV _p);
DMibStaticStorage TV fg_Static();
TV fg_Id(TV _p);
template <typename T> T fg_TId(T _v) { return _v; }
inline TV fg_IdF(TV _p) { return _p; }
inline TV *fg_IdFV(TV *_p) { return _p; }
DMibStaticStorage TV fg_SId(DMibStaticStorage TV _p);
bool fg_B();
void fg_Nop();
void fg_Throw();
void fg_Two(int, int);
void fg_TakeView(TV *_pp);
inline TV *g_pView;
TCFuture<int> fg_Wait();
struct CNeedObj { void f_Need(DMibStaticStorage TV _p); void operator << (DMibStaticStorage TV _p); };
inline CNeedObj g_NeedObj;
struct CNeedCtor { CNeedCtor(DMibStaticStorage TV _p); };
struct CApp : CActor
{
	TCFuture<int> f_Do(DMibStaticStorage TV _p);
	TCFuture<TV> f_Id(TV _p);
	DMibStaticStorage TCFuture<TV> f_SId(DMibStaticStorage TV _p);
};
struct SV { TV m; };
struct SVV { TV *m; };
struct SN { SV s; };
template <typename T> struct TBox { T m; };
template <typename T> struct TPair { T a; T b; };
template <typename F> auto fg_CallF(F _f) { return _f(); }
template <typename F> auto fg_CallFR(F &&_f) { return _f(); }
template <typename T> auto fg_MakeL(T _v) { return [_v] { return _v; }; }
struct SF { TV f_Id(TV _p) const { return _p; } TV *f_IdV(TV *_p) const { return _p; } };
SV fg_IdSV(SV _s);
struct [[clang::scoped_lockable]] CLockLike { CLockLike(); ~CLockLike(); };
template <typename T> DMibStaticStorage TV fg_SOfT(T const &_t);
// Audit 7.
#include <tuple>
#include <memory>
namespace std
{
	template <class T, class... A> T *construct_at(T *_p, A &&..._a) { return ::new ((void *)_p) T(static_cast<A &&>(_a)...); }
}
static __thread char t_GT = 0;
template <typename T> struct TTL { static thread_local char ms_c; };
template <typename T> thread_local char TTL<T>::ms_c = 0;
template <typename T> thread_local char vt_TL = 0;
template <typename T> struct TSM { static char ms_c; };
template <typename T> char TSM<T>::ms_c = 0;
template <typename T> char vt_S = 0;
template <typename T> struct TSM2 { static inline T ms_v{}; };
DMibStaticStorage TV const *g_ppS = &g_q;
struct SVD : SV {};
struct SVV2 : virtual SV { SVV2(TV _a) { m = _a; } };
struct CSD : CS {};
void fg_NeedRef(DMibStaticStorage char const &_r);
DMibStaticStorage char const &fg_StaticRef();
void fg_TakeCtor(CNeedCtor _c);
struct CVNeed { virtual void f_Need(DMibStaticStorage TV _p); };
CVNeed &fg_GetVNeed();
template <typename T> void fg_NeedT(DMibStaticStorage T _p);
void fg_NeedVar(DMibStaticStorage TV _p, ...);
struct CStat { DMibStaticStorage static TV ms_p; };
DMibStaticStorage thread_local TV t_pA = nullptr;
struct CAssign { CAssign &operator = (DMibStaticStorage TV _p); };
inline CAssign g_Assign;
#define MID(x) (x)
#define MSTORE(v, x) ((v) = (x))
#define MLOCAL(t, n, x) t n = x
template <typename T> struct TOpt { T v; bool b; T &operator * () { return v; } T *operator -> () { return &v; } };
template <typename T> struct TRW { T *p; T &get() const { return *p; } };
template <typename T> TRW<T> fg_Ref(T &_r) { return {&_r}; }
// Audit 8.
struct CPS { CSX *m_pOther; CSX &m_rOther; char m_a[2]; char *m_pc; };
inline CPS g_PS{&g_SX, g_SX, {}, nullptr};
DMibStaticStorage CPS const *g_pPS = &g_PS;
DMibStaticStorage CSX const *g_pSX = &g_SX;
inline char const &g_rHeap = *new char(1);
struct SC { char c; };
static auto &[g_bc] = *new SC{};
static auto [g_sbc] = SC{};
char g_Ext = 0;
namespace { char g_Anon = 0; }
struct CStaticCall { static void operator()(DMibStaticStorage TV _p); };
struct CExplicit { void f_Need(this CExplicit const &_Self, DMibStaticStorage TV _p); };
struct CMulti { void operator[](int _i, DMibStaticStorage TV _p); };
struct CPlace { static void *operator new(__SIZE_TYPE__ _Size, DMibStaticStorage TV _p); };
struct CCompound { CCompound &operator+=(DMibStaticStorage TV _p); };
struct CBaseCtor { CBaseCtor(int, DMibStaticStorage TV _p); };
struct CInh : CBaseCtor { using CBaseCtor::CBaseCtor; };
struct CO { int i; CS s; };
struct C2 { TV a; DMibStaticStorage TV b = nullptr; };
void fg_Need2(int _i, DMibStaticStorage TV _p);
struct CNeed2 { void operator()(TV _a, DMibStaticStorage TV _p); };
TCFuture<int> fg_CoNeed(DMibStaticStorage TV _p);
TCFuture<TV> fg_CoId(TV _p);
DMibStaticStorage TCFuture<TV> fg_CoStatic();
struct CApp2 : CActor
{
	TCFuture<int> f_Do2(int _i, DMibStaticStorage TV _p);
	template <typename T> TCFuture<int> f_DoT(DMibStaticStorage T _p);
	TCFuture<int> f_Over(DMibStaticStorage TV _p);
	TCFuture<int> f_Over(int _i);
};
struct CAppD : CApp {};
struct SO { int i; SV s; };

// s26.cpp
// S26: C++26 / C++23 forms (run with -std=c++26).
void s01() { char L = 0; TV p = &L; fg_Need(auto(p)); }
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template <class T> void s02t() { char L = 0; TV a[1] = {&L}; auto [...xs] = a; fg_Need(xs...[0]); }
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void s02t<int>();
template <class T> void s03t(T _t) { auto [...xs] = _t; fg_Need(xs...[0]); }
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void s03() { char L = 0; s03t(SV{&L}); }
void s04() { char L = 0; SV s{&L}; if (auto [m] = s; m) fg_Need(m); }
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void s05() { char L = 0; auto [x [[maybe_unused]]] = SV{&L}; fg_Need(x); }
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void s06() { char L = 0; auto [x DMibStaticStorage] = SV{&L}; (void)x; }
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'x' is a structured binding declared with an annotation ('malterlib-static-storage'), which on a binding is a misus{{.*}}
void s07() { char L = 0; TV p = &gc_C; [[assume((p = &L, true))]]; fg_Need(p); }
void s08() { char L = 0; TV p = &gc_C; auto f = [&](this auto &self, int n) -> void { if (n) self(n - 1); else p = &L; }; f(2); fg_Need(p); }
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void s09() { char L = 0; auto _ = &L; auto _ = &gc_C; (void)L; }
template <class T> void s10t() { char L = 0; TV p = &gc_C; auto [...xs] = SV{&L}; ((p = xs), ...); fg_Need(p); }
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void s10t<int>();
template <class T> void s11t() { char L = 0; TV a[2] = {&gc_C, &L}; auto &[...xs] = a; fg_Need(xs...[1]); }
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void s11t<int>();
template <class T> void s12t() { char L = 0; TV a[2] = {&gc_C, &gc_C}; auto &[...xs] = a; ((xs = &L), ...); fg_Need(a[0]); }
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void s12t<int>();
// s27.cpp
// S27: pack indexing and binding packs (C++26).
template <class... A> void p01(A... _a) { fg_Need(_a...[0]); }
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void p01b() { char L = 0; p01((TV)&L); }
template <class... A> void p02(A... _a) { TV p = _a...[0]; fg_Need(p); }
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void p02b() { char L = 0; p02((TV)&L); }
template <class T> void p03() { char L = 0; TV a[2] = {&L, &L}; auto [...xs] = a; fg_Need(xs...[0]); }
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void p03<int>();
template <class T> void p04() { char L = 0; TV a[2] = {&L, &L}; auto [x, ...xs] = a; fg_Need(x); (void)sizeof...(xs); }
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void p04<int>();
template <class T> void p05() { char L = 0; SV s{&L}; auto [...xs] = s; TV p = xs...[0]; fg_Need(p); }
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void p05<int>();
template <class T> void p06() { char L = 0; TV a[1] = {&gc_C}; auto &[...xs] = a; xs...[0] = &L; fg_Need(a[0]); }
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void p06<int>();
template <class T> void p07() { char L = 0; auto [...xs] = SV{&L}; fg_Need(xs...); }
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void p07<int>();
template <class... A> void p08(A... _a) { g_p = _a...[0]; }
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void p08b() { char L = 0; p08((TV)&L); }
template <class T> void p09() { char L = 0; DMibStaticStorage auto [...xs] = SV{&L}; (void)sizeof...(xs); }
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '[xs]' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is only for{{.*}}
template void p09<int>();
template <class T> void p10() { char L = 0; TV a[1] = {&L}; auto [...xs] = a; [&] { fg_Need(xs...[0]); }(); }
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
template void p10<int>();
// s28.cpp
// S28: what else makes an instantiated body "dependent", with a bug elsewhere in it.
template <class... A> void q01(A... _a) { (fg_Need(_a), ...); }
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q01b() { char L = 0; q01((TV)&L); }
template <class... A> void q02(A... _a) { [&_a...] { fg_Need(_a...[0]); }(); }
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q02b() { char L = 0; q02((TV)&L); }
template <class... A> void q03(A... _a) { [...xs = _a] { (fg_Need(xs), ...); }(); }
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q03b() { char L = 0; q03((TV)&L); }
template <class... A> void q04(A... _a) { using T = A...[0]; T p = _a...[0]; (void)p; char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q04b() { q04(1); }
template <class... A> void q05(A...) { using T = A...[0]; T p{}; (void)p; char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q05b() { q05(1); }
template <class... A> void q06(A... _a) { static_assert(sizeof(_a...[0]) > 0); char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q06b() { q06(1); }
template <class... A> void q07(A... _a) { (void)sizeof(_a...[0]); char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q07b() { q07(1); }
template <class... A> struct TQ8 { static A...[0] *f(); };
template <class... A> A...[0] *TQ8<A...>::f() { char L = 0; fg_Need(&L); return nullptr; }
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q08b() { TQ8<int>::f(); }
template <class... A> void q09(A... _a) { if constexpr (sizeof...(A) > 0) { auto x = _a...[0]; (void)x; } char L = 0; g_p = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void q09b() { q09(1); }
template <class... A> TCFuture<int> q10(A... _a) { auto x = _a...[0]; (void)x; co_await fg_Wait(); char L = 0; fg_Need(&L); co_return 0; }
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q10b() { (void)q10(1); }
template <class... A> struct TQ11 { void f(A...[0] _x) { char L = 0; fg_Need(&L); (void)_x; } };
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q11b() { TQ11<int>{}.f(0); }
template <int... I> void q12() { int x = I...[0]; (void)x; char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q12b() { q12<1>(); }
template <class... A> void q13(A... _a) { auto l = [&] { return _a...[0]; }; (void)l(); char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void q13b() { q13(1); }
// s29.cpp
// S29: other candidates for an instantiated body clang leaves instantiation-dependent, each with a bug elsewhere in it.
struct HasF { void f(); };
template <class T> void r01() { if constexpr (requires (T t) { t.f(); }) {} char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r01b() { r01<HasF>(); r01<int>(); }
template <class T> void r02() { auto l = []<int... J>() { return (J + ... + 0); }; (void)l.template operator()<1, 2>(); char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:141: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r02b() { r02<int>(); }
template <class... A> void r03(A... _a) { auto l = [&]<class... B>(B... _b) { return sizeof...(B) + sizeof...(_a); }; (void)l(1); char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:151: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r03b() { r03(1, 2); }
template <class T> void r04() { constexpr bool b = requires { typename T::type; }; (void)b; char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r04b() { r04<int>(); }
template <class... A> void r05(A... _a) { auto t = [_a...] { return sizeof...(_a); }; (void)t(); char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r05b() { r05(1); }
template <auto... V> void r06() { constexpr auto x = (V + ...); (void)x; char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r06b() { r06<1, 2>(); }
template <class T> void r07() { T x{}; auto [a] = x; (void)a; char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r07b() { r07<SV>(); }
template <class... A> void r08(A... _a) { int arr[] = {_a...}; (void)arr; char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r08b() { r08(1, 2); }
template <class T> concept CC9 = requires { sizeof(T); };
template <class T> void r09() requires CC9<T> { char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r09b() { r09<int>(); }
template <class T> void r10() { auto l = [](auto x) requires CC9<decltype(x)> { return x; }; (void)l(1); char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r10b() { r10<int>(); }
template <class... A> void r11(A... _a) { [&] { (void)_a...[0]; }(); char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r11b() { r11(1); }
template <class... A> void r12(A... _a) { auto x = (_a...[0]); (void)x; char L = 0; fg_Need(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r12b() { r12(1); }
template <class T> void r13() { char L = 0; if constexpr (sizeof(T) == 4) fg_Need(&L); else { auto [...xs] = SV{&L}; (void)sizeof...(xs); } }
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void r13b() { r13<int>(); }
// s30.cpp
template <class... A> void t01(A... _a) { auto l = [&] { auto x = _a...[0]; (void)x; char L = 0; fg_Need(&L); }; l(); }
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void t01b() { t01(1); }
struct CT2 : CActor { template <class... A> TCFuture<int> f_Do(A... _a) { auto x = _a...[0]; (void)x; char L = 0; g_p = &L; co_return 0; } };
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void t02b(CT2 &_a) { (void)_a.f_Do(1); }
template <class... A> struct TT3 { static void f(A... _a) { char L = 0; g_p = (fg_B() ? _a...[0] : &L); } };
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void t03b() { TT3<TV>::f(&gc_C); }
