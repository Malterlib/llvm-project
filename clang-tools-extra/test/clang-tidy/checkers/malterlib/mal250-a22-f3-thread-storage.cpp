// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs -fms-extensions -fopenmp


// Assignment 22 item 3 (CONTRACTS.md §2.5.0, after the ninth audit, F3): thread storage is asked of the declaration by
// one function that knows every spelling (`thread_local`, `__thread`, `_Thread_local`, `__declspec(thread)`, OpenMP
// `threadprivate`); never static storage for this rule. The ninth audit's var/w2.cpp and w3.cpp.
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

// W2: __declspec(thread) (-fms-extensions; the same on --target=x86_64-pc-windows-msvc).
__declspec(thread) char t_DS = 0;
void w01() { fg_Need(&t_DS); }
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
struct CW2 { __declspec(thread) static char ms_c; };
__declspec(thread) char CW2::ms_c = 0;
void w02() { fg_Need(&CW2::ms_c); }
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w03() { __declspec(thread) static char s_c = 0; fg_Need(&s_c); }
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
__declspec(thread) CSX t_SX9;
void w04() { fg_Need(&t_SX9.m_c); }
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w05() { DMibStaticStorage TV p = &t_DS; (void)p; }
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may {{.*}}
struct CW6 { DMibStaticStorage TV m_p = &t_DS; };
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void w06() { CW6 c; (void)c; }
void w07(DMibStaticStorage TV _p = &t_DS);
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w07b() { w07(); }
DMibStaticStorage TV g_pW8 = &t_DS;
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_pW8' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here {{.*}}
// W3: OpenMP threadprivate (-fopenmp).
char g_OMP = 0;
#pragma omp threadprivate(g_OMP)
void v01() { fg_Need(&g_OMP); }
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
DMibStaticStorage TV g_pV2 = &g_OMP;
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_pV2' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here {{.*}}
// The other spellings, which were known.
__thread char t_GnuThread = 0;
void w20() { fg_Need(&t_GnuThread); }
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
thread_local char t_ThreadLocal = 0;
void w21() { fg_Need(&t_ThreadLocal); }
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w22() { static _Thread_local char s_c = 0; fg_Need(&s_c); }
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
