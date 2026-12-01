// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs


// Assignment 22 item 2 (CONTRACTS.md §2.5.0, after the ninth audit, F2): a lambda's body is code wherever the lambda is
// written: inside `decltype`, an alias, a default template argument, any unevaluated operand. The naming visitor enters
// it, and the root finder takes its call operator as a root (also of a closure type clang instantiates for a default
// template argument or an alias template, which has no lambda expression of its own). The ninth audit's var/u2.cpp,
// u3.cpp, v9.cpp and u1.cpp u04, u19.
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

// U2: what the naming rule must find inside a lambda written in decltype, whose closure is then run.
using FA = decltype([] { char L = 0; void (*pf)(TV) = fg_Need; pf(&L); });
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void ua() { FA{}(); }
using FB = decltype([] { CS s; TV CS::*pm = &CS::m_p; char L = 0; s.*pm = &L; });
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
void ub() { FB{}(); }
using FC = decltype([] { static TV *const s = &g_p; char L = 0; *s = &L; });
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void uc() { FC{}(); }
using FD = decltype([] { static TV *const &r = &g_p; char L = 0; *r = &L; });
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void ud() { FD{}(); }
using FE = decltype([] { char L = 0; void (*pf)(TV) = [](DMibStaticStorage TV) {}; pf(&L); });
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticStorage, can call it with what is{{.*}}
void ue() { FE{}(); }
template <class F> void fg_CallWith(F _f, TV _p) { _f(_p); }
using FF = decltype([] { char L = 0; fg_CallWith(fg_Need, &L); });
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void uf() { FF{}(); }
using FG = decltype([] { char L = 0; fg_CallWith(&CNeedObj::f_Need == nullptr ? fg_Need : fg_Need, &L); });
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: a pointer to 'f_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStora{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:91: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void ug() { FG{}(); }
template <class T = decltype([] { char L = 0; void (*pf)(TV) = fg_Need; pf(&L); })> void fh() { T{}(); }
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'operator()' is not analysed by the malterlib checks because it uses a lambda whose closure type only a template's {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void uh() { fh(); }
void ui() { decltype([] { char L = 0; void (*pf)(TV) = fg_Need; pf(&L); }) f; f(); }
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
auto fj() -> decltype([] { char L = 0; void (*pf)(TV) = fg_Need; pf(&L); }) { return {}; }
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void uj() { fj()(); }
using FK = decltype([] { static TV *s = &g_p; char L = 0; *s = &L; });
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void uk() { FK{}(); }
using FL = decltype([] { TV *const s = &g_p; char L = 0; *s = &L; });
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void ul() { FL{}(); }
// Control: the same written as a plain lambda.
void um() { [] { char L = 0; void (*pf)(TV) = fg_Need; pf(&L); }(); }
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
using FN = __typeof__([] { char L = 0; void (*pf)(TV) = fg_Need; pf(&L); });
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void un() { FN{}(); }
// U3: the C++20 deleter idiom with a decltype lambda, and an annotated-member view in such a body.
template <class T, class D> struct TUnique9 { T *m_p; ~TUnique9() { D{}(m_p); } };
struct CRes9 { DMibStaticStorage TV m_p = &gc_C; };
using CDeleter9 = decltype([](CRes9 *_p) { TV *pv = &_p->m_p; char L = 0; *pv = &L; delete _p; });
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void u3a() { TUnique9<CRes9, CDeleter9> u{new CRes9}; }
using CDeleter10 = decltype([](CRes9 *_p) { TV CRes9::*pm = &CRes9::m_p; char L = 0; _p->*pm = &L; delete _p; });
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: a pointer to 'm_p', a member declared to point to what has static storage duration (DMibStaticStorage), is taken he{{.*}}
void u3b() { TUnique9<CRes9, CDeleter10> u{new CRes9}; }
// V9: a decltype lambda in a class template.
template <class T> struct TD9 { using F = decltype([] { char L = 0; void (*pf)(TV) = fg_Need; pf(&L); }); };
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: a pointer to 'fg_Need', which has a parameter declared to point to what has static storage duration (DMibStaticStor{{.*}}
void v9c() { TD9<int>::F{}(); }
// U1: lambdas written in a default template type argument and in an alias template (neither engine reported them before).
template <class T = decltype([] { char L = 0; fg_Need(&L); })> void u04t() { T{}(); }
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'operator()' is not analysed by the malterlib checks because it uses a lambda whose closure type only a template's {{.*}}
void u04() { u04t(); }
template <class T> using AU19 = decltype([] { char L = 0; fg_Need(&L); });
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'operator()' is not analysed by the malterlib checks because it uses a lambda whose closure type only a template's {{.*}}
void u19() { AU19<int>{}(); }
