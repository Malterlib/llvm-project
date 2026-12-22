// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 20 item 5 (CONTRACTS.md §2.5.0, after the seventh audit): the stated limits shared with the old engine.
// Lines marked LIMIT are wrong code that neither engine reports (the seventh audit's h8.cpp and h3.cpp): a later change
// that starts reporting one of them fails this test and is noticed; the RUN line of the old engine pins its silence too.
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

template <typename F> int fg_RunT(F &&_f) { _f(); return 0; }
// (a) A write of an annotated member through the representation of its object: memcpy or a bit cast of the whole
// object, a reinterpret_cast or union pun, pointer arithmetic from a neighbouring member, offsetof arithmetic, a byte
// buffer.
struct SU2 { TV a; TV b; };
union UA { DMibStaticStorage TV a; TV b; };
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'a' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is only for a {{.*}}
void w01(TV _pF) { SU2 u{_pF, _pF}; CS s; __builtin_memcpy(&s, &u, sizeof s); fg_Need(s.m_p); } // LIMIT
void w02(TV _pF) { SU2 u{_pF, _pF}; CS s = __builtin_bit_cast(CS, u); fg_Need(s.m_p); } // LIMIT
void w03(TV _pF) { SU2 u{_pF, _pF}; fg_Need(reinterpret_cast<CS &>(u).m_p); } // LIMIT
void w04(TV _pF) { union { CS s; SU2 u; } x{}; x.u.a = _pF; fg_Need(x.s.m_p); } // LIMIT
void w05(TV _pF) { CS s; reinterpret_cast<SU2 &>(s).a = _pF; fg_Need(s.m_p); } // LIMIT
void w06(TV _pF) { CS s; TV *pp = reinterpret_cast<TV *>(&s); *pp = _pF; fg_Need(s.m_p); } // LIMIT
void w07(TV _pF) { CS s; TV *pp = &s.m_q - 1; *pp = _pF; fg_Need(s.m_p); } // LIMIT
void w08(TV _pF) { CS s; *reinterpret_cast<TV *>(reinterpret_cast<char *>(&s) + __builtin_offsetof(CS, m_p)) = _pF; fg_Need(s.m_p); } // LIMIT
void w09(TV _pF, CS &_s) { SU2 u{_pF, _pF}; __builtin_memcpy(&_s, &u, sizeof u); } // LIMIT
void w10(TV _pF) { CS s; void *pv = &s; static_cast<SU2 *>(pv)->a = _pF; fg_Need(s.m_p); } // LIMIT
void w11(TV _pF) { UA x{.a = nullptr}; x.b = _pF; fg_Need(x.a); } // B reported by both engines (not a limit)
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w12(TV _pF) { UA x{.b = _pF}; fg_Need(x.a); } // B reported by both engines (not a limit)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void w16(TV _pF) { CS s; struct SP { TV *p; } h{&s.m_p}; *h.p = _pF; fg_Need(s.m_p); } // B reported by both engines (not a limit)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void w17(TV _pF) { CS s[2]; TV *pp = &s[0].m_q + 1; *pp = _pF; fg_Need(s[1].m_p); } // LIMIT
void w18(TV _pF) { CS s; char *pc = reinterpret_cast<char *>(&s); TV q = _pF; __builtin_memcpy(pc, &q, sizeof q); fg_Need(s.m_p); } // LIMIT
void w19(TV _pF) { alignas(CS) unsigned char b[sizeof(CS)]; TV q = _pF; __builtin_memcpy(b, &q, sizeof q); fg_Need(std::launder(reinterpret_cast<CS *>(b))->m_p); } // LIMIT
void w20(TV _pF) { CS s; std::construct_at(&s.m_p, _pF); fg_Need(s.m_p); } // B reported by both engines (not a limit)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// (b) A member function called during construction that reads a member in its own body.
struct G2 { int m_i; DMibStaticStorage TV m_p = &gc_C; void f_Use() { fg_Need(m_p); } G2() : m_i(fg_RunT([this] { f_Use(); })) {} }; // W (Assignment 91 item 4: a closure that leaves, made while m_p has no value: reported whatever it reads; was a LIMIT)
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
// (c) A base initialized from a member, or from a later base's member.
struct B02 { int m_x; B02(TV _p) : m_x(0) { g_p = _p; } };
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
struct M02 { DMibStaticStorage TV m_p = &gc_C; };
struct VB { DMibStaticStorage TV m_p = &gc_C; };
struct VX { VX(TV _p) { g_p = _p; } };
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
struct D02 : B02, M02 { D02() : B02(m_p) {} }; // LIMIT
struct D03 : B02 { DMibStaticStorage TV m_p = &gc_C; D03() : B02(m_p) {} }; // LIMIT
struct VD2 : virtual VX, VB { VD2() : VX(m_p) {} }; // LIMIT
void c01() { char L = 0; fg_Need(&L); } // B a control reported by both engines
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// Assignment 21 item 3 (CONTRACTS.md §2.5.0, after the eighth audit): more limits shared with the old engine.
// (d) A member read after an explicit destructor call (and before the object is made again).
struct CH21 { CS m_s; };
void l01(CH21 &_h) { _h.m_s.~CS(); fg_Need(_h.m_s.m_p); new (&_h.m_s) CS; } // LIMIT
void l02() { CS s; s.~CS(); fg_Need(s.m_p); new (&s) CS; } // LIMIT
// (e) _Atomic(T) deduced into an annotated template parameter: no limit any more, an atomic pointer is a pointer slot
// (DEFINITION-2 2.3.5).
template <typename T> void fg_NeedT21(DMibStaticStorage T _p);
void l03() { char L = 0; _Atomic(TV) a = &L; fg_NeedT21(a); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not{{.*}}
// (f) The catch-parameter misuse inside a generic lambda.
void l04() { [](auto) { char L = 0; try { throw &L; } catch (DMibStaticStorage TV x) { (void)x; } }(0); } // LIMIT
// (g) An awaited actor call whose target is annotated on its result is not a source (a false positive of both engines):
// the test header's bound calls give an int, so it is pinned by the real-header gate (real-headers/wrong-edits8.cpp C1).
// Assignment 22 item 8 (CONTRACTS.md §2.5.0, after the ninth audit): two more limits shared with the old engine.
// (h) `co_return &L` into a promise whose return_value parameter is annotated (the ninth audit's var/a4.cpp e03).
struct CCoRV22
{
	struct promise_type
	{
		CCoRV22 get_return_object();
		std::suspend_never initial_suspend() noexcept;
		std::suspend_never final_suspend() noexcept;
		void return_value(DMibStaticStorage TV _p);
		void unhandled_exception();
	};
};
CCoRV22 l05() { char L = 0; co_return &L; } // LIMIT
// (i) `auto *p = this; ... p->m_p` in a member initializer before m_p has its value (the ninth audit's var/n1.cpp N04).
struct CN22 { int m_i; DMibStaticStorage TV m_p = &gc_C; CN22() : m_i(({ auto *p = this; fg_NeedI(p->m_p); })) {} }; // LIMIT
// Assignment 27 item 4 (the second audit of DMibActorEntriesOf): limits of that rule shared with the old engine.
struct CEntry27 { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry27 g_Foreign27;
struct CDerived27 : CEntry27 {};
inline CDerived27 g_ForeignD27;
template <typename T> struct TCPool27 { T *f_GetFirst(); };
template <typename T> struct TCPointers27
{
	using value_type = T *;
	T *&operator [] (int);
	T *const &operator [] (int) const;
	void f_Insert(T *_p);
	void f_SetLen(int _Len);
	void f_Resize(int _Len);
};
template <typename T> struct DMibIntrusiveCollection TCFree27 { using value_type = T; void f_InsertLast(T *_p); T *f_Pop(); };
struct CApp27 : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool27<CEntry27> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCPointers27<CEntry27> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry27 *mp_pCur = nullptr;
	// (l) A reference collection member is a misuse ("neither points"), reported at it; nothing given to it is judged.
	DMibActorEntriesOf(mp_Pool) TCFree27<CEntry27> &mp_rFree;
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_rFree' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to an element{{.*}}
	CApp27(TCFree27<CEntry27> &_r) : mp_rFree(_r) {}
	// (j) f_SetLen and f_Resize, removing names, on a pointer-form collection leave the new slots indeterminate (the real
	// TCVector<T *>::f_SetLen does); what is then read from them is credited as an entry.
	void l06() { mp_Ptrs.f_SetLen(4); mp_pCur = mp_Ptrs[3]; } // LIMIT
	void l07() { mp_Ptrs.f_Resize(4); mp_pCur = mp_Ptrs[3]; } // LIMIT
	// (k) A member function template's annotated `T *` parameter, instantiated with a class derived from the element:
	// the annotation is a misuse in that instantiation (it points to another type than the element), so nothing given
	// to it is judged (of the element type itself it is judged: l08b).
	template <typename T> void fp_TT(DMibActorEntriesOf(mp_Pool) T *_p) { (void)_p; }
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its type neither points to an element of 'm{{.*}}
	void l08() { fp_TT<CDerived27>(&g_ForeignD27); } // LIMIT
	void l08b() { fp_TT<CEntry27>(&g_Foreign27); } // W, reported by both engines
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
	void l09() { mp_rFree.f_InsertLast(&g_Foreign27); } // LIMIT
};
// Assignment 28 item 2 (CONTRACTS.md §2.5.0, "A cast that removes const forms a view"): a view made const and cast back
// inside a CONSTANT initializer of an object with static storage duration (the naming visitor takes the conversion to
// const as the end of the view; the lowering keeps only the constant's value).
auto &&r_Limit28 = const_cast<TV *>(static_cast<TV const *>(&g_p));
void l10() { char L = 0; *r_Limit28 = &L; } // LIMIT
static TV *const &rs_Limit28 = (TV *)static_cast<TV const *>(&g_p);
void l11() { char L = 0; *rs_Limit28 = &L; } // LIMIT
