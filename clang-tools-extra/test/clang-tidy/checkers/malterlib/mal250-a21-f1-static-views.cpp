// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 21 item 1 (CONTRACTS.md §2.5.0, after the eighth audit, F1): a non-const view of an annotated slot formed
// in the constant initializer of an object with static storage duration (a static local, a namespace-scope variable,
// a static data member, a variable template, a lifetime-extended temporary, a file-scope compound literal, an
// initializer_list's array, a structured binding of such) is a leaving, found by naming where it is written; a view
// made const there is none. The eighth audit's var/v1.cpp, v2.cpp, v3.cpp, v5.cpp, v7.cpp.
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
// v1.cpp
// F1 variations: a view of an annotated slot formed in a constant initializer through a lifetime-extended temporary.
void v01() { static TV *const &r = &g_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v02() { thread_local TV *const &r = &g_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v03() { static TV *&&r = &g_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v04() { static auto &&r = &g_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TV *const &g_rView = &g_p;
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v05() { char L = 0; *g_rView = &L; }
TV *g_pView2 = &g_p;
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v06() { char L = 0; *g_pView2 = &L; }
void v07() { static TV *const &r = &g_aS[1].m_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct CV8 { static inline TV *const &ms_r = &g_p; };
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v08() { char L = 0; *CV8::ms_r = &L; }
void v09() { static std::initializer_list<TV *> l = {&g_p}; char L = 0; **l.begin() = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct SVR { TV *p; };
void v10() { static SVR const &r = {&g_p}; char L = 0; *r.p = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v11() { static TV *const a[] = {&g_p}; char L = 0; *a[0] = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v12() { static SVR const s = {&g_p}; char L = 0; *s.p = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v13() { char L = 0; *[] { static TV *const &r = &g_p; return r; }() = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
template <class T> void v14(T) { static TV *const &r = &g_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
template void v14<int>(int);
TCFuture<int> v15() { static TV *const &r = &g_p; co_await fg_Wait(); char L = 0; *r = &L; co_return 0; }
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v16() { static TV *const &r = &g_p; fg_TakeView(r); }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v17() { static TV *const &r = &g_p; g_pView = r; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v18() { static TV *const &r = (&g_p); char L = 0; TV *p = r; *p = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v19() { static constexpr TV *const &r = &g_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v20() { static TV *const &r = &CStat::ms_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'ms_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here w{{.*}}
void v21() { static TV *const &r = &g_p; char L = 0; fg_Exchange(*r, &L); }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v22() { static TV const *const &r = &g_p; (void)r; }   // a const view: correct
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v23() { static TV *const &r = fg_B() ? &g_p : nullptr; char L = 0; *r = &L; } // dynamic init
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
static TV *const &g_rView3 = &g_p;
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v24() { char L = 0; *g_rView3 = &L; }
void v25() { static TV &r = g_p; char L = 0; r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v26() { static TV *const *const &r = &g_pView; (void)r; }
// v2.cpp
void w01() { static void (*const &rf)(TV) = fg_Need; char L = 0; rf(&L); }
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void w02() { static TV CS::*const &rpm = &CS::m_p; char L = 0; g_aS[0].*rpm = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticS{{.*}}
void w03() { static auto const &rl = [] { return &g_p; }; char L = 0; *rl() = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w04() { static TV *const &r = &*&g_p; char L = 0; *r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w05() { static TV *const &r = &g_p; (void)r; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
struct CW6 { TV *m; };
void w06() { static CW6 const &r = CW6{&g_p}; char L = 0; *r.m = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w07() { static TV *const (&ra)[1] = {&g_p}; char L = 0; *ra[0] = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w08() { static auto const &p = std::pair<TV *, int>(&g_p, 0); char L = 0; *p.first = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// v3.cpp
// F1 through other constant bases: compound literals.
TV **g_ppc1 = (TV *[]){&g_p};
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v31() { char L = 0; **g_ppc1 = &L; }
SVV *g_psv = (SVV[]){{&g_p}};
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v32() { char L = 0; *g_psv->m = &L; }
void v33() { static TV **s = (TV *[]){&g_p}; char L = 0; **s = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
static TV *const *g_ppc2 = (TV *const[]){&g_p};
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v34() { char L = 0; **g_ppc2 = &L; }
struct CV35 { TV **m_pp = (TV *[]){&g_p}; };
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void v35() { CV35 c; char L = 0; **c.m_pp = &L; }
void v36() { static SVV const &r = (SVV){&g_p}; char L = 0; *r.m = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// v5.cpp
void y01() { static auto &&[x] = SVV{&g_p}; char L = 0; *x = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void y02() { static auto const &[x] = SVV{&g_p}; char L = 0; *x = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
auto &&[g_y3] = SVV{&g_p};
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void y03() { char L = 0; *g_y3 = &L; }
void y04() { static TV *const &r = (TV *)&g_p; char L = 0; *r = &L; }       // a static reference to a temporary, the plain form
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void y05() { static TV *const &r = &g_p; (void)r; }                           // formed, never written (old reports: the formation)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// v7.cpp
struct CSR { TV &r; };
void k01() { static CSR const &s = CSR{g_p}; char L = 0; s.r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k02() { static CSR const s{g_p}; char L = 0; s.r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void k03() { CSR const &s = CSR{g_p}; char L = 0; s.r = &L; }
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// One finding where the initializer is dynamic (a root of its own); a reference to const bound to the slot is a const view.
void q01() { static TV *const &r = fg_B() ? &g_p : nullptr; char L = 0; *r = &L; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TV *g_q02 = fg_B() ? &g_p : nullptr; // B
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void q03() { static TV const *const &r = &g_p; (void)r; } // C
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
TV const *const &g_q04 = &g_p; // C
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void q05() { static TV const &r = g_p; (void)r; } // C
TV const &g_q06 = g_p; // C
void q07() { TV &rv = g_p; static TV *const &r = &rv; char L = 0; *r = &L; } // B through a local reference to the slot
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void q08() { TV &rt0 = *(&g_p); static TV *const &r = &rt0; char L = 0; *r = &L; } // B through *& and a reference
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void q09() { TV const &rt0 = *(&g_p); static TV *const &r = const_cast<TV *>(&rt0); char L = 0; *r = &L; } // B a const reference's address, made non-const
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void q10() { TV &rt0 = *(&g_p); static TV *const &r = [&] { return &rt0; }(); char L = 0; *r = &L; } // B in a lambda called in the initializer
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
