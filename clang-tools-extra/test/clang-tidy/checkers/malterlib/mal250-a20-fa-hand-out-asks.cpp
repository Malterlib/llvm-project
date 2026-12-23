// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Assignment 20 item 1 (CONTRACTS.md §2.5.0, after the seventh audit, F-A): the hand-out of a closure asks the same
// question the direct form asks. A closure made while the object it captures is under initialization is reported when
// its own root, or the root of a closure made in it, asks whether that object or a member of it has its value: a load
// of an annotated member, a call of a function annotated on its result with the object as the object or an argument,
// an annotated conversion function. The seventh audit's var/f3.cpp and h3.cpp R2.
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
int fg_Run(TCFunction<void ()> const &_f);
template <typename F> int fg_RunT(F &&_f) { _f(); return 0; }
struct X1;
DMibStaticStorage TV fg_SOfX(X1 const &_x);
// An annotated-result function called on, or with, the object under construction, inside a closure that runs during construction.
struct X1 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X1() : m_i(fg_RunT([this] { fg_Need(f_S()); })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X2 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X2() : m_i(fg_Run([this] { g_p = f_S(); })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X3 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X3() : m_i(({ auto l = [this] { DMibStaticStorage TV r = f_S(); (void)r; }; l(); 0; })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value, so it hol{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:162: warning: 'r' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a {{.*}}
struct X4 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X4() : m_i(fg_RunT([this] { [this] { fg_Need(f_S()); }(); })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X5 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X5() : m_i(fg_RunT([this] { auto k = [this] { fg_Need(f_S()); }; k(); })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X6 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X6() : m_i(fg_RunT([&] { fg_Need(this->f_S()); })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X7 { int m_i; DMibStaticStorage TV m_p = &gc_C; X7(); };
DMibStaticStorage TV fg_SOf7(X7 const &_x);
X7::X7() : m_i(fg_RunT([this] { fg_Need(fg_SOf7(*this)); })) {}
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X8 { int m_i; DMibStaticStorage TV m_p = &gc_C; X8(); };
DMibStaticStorage TV fg_SOf8(X8 const *_x);
X8::X8() : m_i(fg_RunT([this] { fg_Need(fg_SOf8(this)); })) {}
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X9 { TCFunction<void ()> m_f; int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X9() : m_f([this] { fg_Need(f_S()); }), m_i((m_f(), 0)) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X10 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage operator TV() const { return m_p; } X10() : m_i(fg_RunT([this] { fg_Need(*this); })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct X11 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X11() : m_i(fg_RunT(^{ fg_Need(f_S()); })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'X11' is not analysed by the malterlib checks because it uses a block capturing this while the object is made; noth{{.*}}
struct X12 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X12() : m_i(({ auto g = [this](auto) { fg_Need(f_S()); }; g(0); 0; })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value, so it hol{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:153: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
struct X13 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } X13() : m_i(fg_RunT([&self = *this] { fg_Need(self.f_S()); })) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
// controls: the same call directly in the initializer (expected reported by both)
struct Y1 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } Y1() : m_i(fg_NeedI(f_S())) {} };
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
struct Y2 { int m_i; DMibStaticStorage TV m_p = &gc_C; Y2(); };
DMibStaticStorage TV fg_SOfY2(Y2 const &_x);
Y2::Y2() : m_i(fg_NeedI(fg_SOfY2(*this))) {}
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// right: the member has its value when the closure runs
struct Z1 { DMibStaticStorage TV m_p = &gc_C; int m_i; DMibStaticStorage TV f_S() const { return m_p; } Z1() : m_i(fg_RunT([this] { fg_Need(f_S()); })) {} };
struct R2 { int m_i; DMibStaticStorage TV m_p = &gc_C; DMibStaticStorage TV f_S() const { return m_p; } R2() : m_i(fg_RunT([this] { fg_Need(f_S()); })) {} }; // B (h3 R2)
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
