// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 20 item 2 (CONTRACTS.md §2.5.0, after the seventh audit, F-B): a root the engine doesn't analyse for any
// reason is a refused function, warned with the same "not analysed" warning: here a chain of default arguments with a
// scoped-lockable (or noreturn-destructor) temporary deep enough that clang's control-flow graph can't be built (the
// seventh audit's var/h6.cpp), warned at the function's name with the reason.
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
struct [[clang::scoped_lockable]] CLockLike { CLockLike(); ~CLockLike(); };
struct CNoRet { [[noreturn]] ~CNoRet(); };
int fa0(CLockLike const & = CLockLike());
int fa1(int = fg_B() ? fa0() : fa0());
int fa2(int = fg_B() ? fa1() : fa1());
int fa3(int = fg_B() ? fa2() : fa2());
int fa4(int = fg_B() ? fa3() : fa3());
int fa5(int = fg_B() ? fa4() : fa4());
int fa6(int = fg_B() ? fa5() : fa5());
int fa7(int = fg_B() ? fa6() : fa6());
int fa8(int = fg_B() ? fa7() : fa7());
int fa9(int = fg_B() ? fa8() : fa8());
int fa10(int = fg_B() ? fa9() : fa9());
int fa11(int = fg_B() ? fa10() : fa10());
int fa12(int = fg_B() ? fa11() : fa11());
int fa13(int = fg_B() ? fa12() : fa12());
int fa14(int = fg_B() ? fa13() : fa13());
void e01() { char L = 0; fg_Need(&L); (void)fa14(); }  // B (refused: the control-flow graph clang does not build)
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'e01' is not analysed by the malterlib checks because it uses code clang can't build a control-flow graph for; noth{{.*}}
void e02() { char L = 0; fg_Need(&L); (void)fa11(); }  // B 11 levels: analysed
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void e03(TV _pF) { (void)fa13(); g_p = _pF; } // B 13 levels: analysed
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
int fb0(CNoRet const & = CNoRet());
int fb1(int = fg_B() ? fb0() : fb0());
int fb2(int = fg_B() ? fb1() : fb1());
int fb3(int = fg_B() ? fb2() : fb2());
int fb4(int = fg_B() ? fb3() : fb3());
int fb5(int = fg_B() ? fb4() : fb4());
int fb6(int = fg_B() ? fb5() : fb5());
int fb7(int = fg_B() ? fb6() : fb6());
int fb8(int = fg_B() ? fb7() : fb7());
int fb9(int = fg_B() ? fb8() : fb8());
int fb10(int = fg_B() ? fb9() : fb9());
int fb11(int = fg_B() ? fb10() : fb10());
int fb12(int = fg_B() ? fb11() : fb11());
int fb13(int = fg_B() ? fb12() : fb12());
int fb14(int = fg_B() ? fb13() : fb13());
void e04(TV _pF) { g_p = _pF; (void)fb14(); } // B (refused: a noreturn destructor)
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'e04' is not analysed by the malterlib checks because it uses code clang can't build a control-flow graph for; noth{{.*}}
struct CD { int m_x = fa14(); DMibStaticStorage TV m_p = &gc_C; CD(TV _pF) { m_p = _pF; } }; // B (refused: the default member initializer in the constructor)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'CD' is not analysed by the malterlib checks because it uses code clang can't build a control-flow graph for; nothi{{.*}}
struct CE { int m_x = fa14(); DMibStaticStorage TV m_p = nullptr; };
void e05(TV _pF) { CE e{0, _pF}; (void)e; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void e06(TV _pF) { CE e{.m_p = _pF}; (void)e; }  // B the default member initializer of m_x runs in braces
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void e07() { char L = 0; [&] { (void)fa14(); fg_Need(&L); }(); } // B (refused: the body of a lambda called in place)
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'e07' is not analysed by the malterlib checks because it uses code clang can't build a control-flow graph for; noth{{.*}}
