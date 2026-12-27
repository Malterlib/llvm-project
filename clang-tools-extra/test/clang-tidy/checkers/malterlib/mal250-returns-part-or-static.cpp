// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibReturnsPartOrStatic() (R407 (b)): each result is what the source is given, a part of it by containment, or an object with static
// storage. In the body that is verified; for who calls it the word says only how long the result lives: no authority over entries, nothing for
// malterlib-cast-away-const (mal250-returns-part-or-static-callers). W: reported; C: clean.
#include "malterlib-actor-phase.h"
#define PART DMibReturnsPart()
#define WORD DMibReturnsPartOrStatic()
#define NOTBACK [[clang::annotate("malterlib-not-given-back")]]
#define KEEPS DMibKeepsArgument
#define OWNED [[clang::annotate("malterlib-owned-part")]]
struct CS { CS(); CS(CS const &); ~CS(); CS &operator = (CS const &); char *m_p; bool f_IsEmpty() const; }; CS fg_MakeS(); inline CS const gc_Empty; inline CS g_Changes; inline CS const *g_pS; thread_local CS g_tl; struct CObj; inline CObj const *g_pO; void fg_Lock();
template <typename... P> struct TCPar { }; template <typename A, typename... P> struct TCPar<A, P...> { A m_a; TCPar<P...> m_r; }; template <typename T, typename F, typename... P> struct TCCall { F m_f; T m_Actor; TCPar<P &...> m_Params; }; template <typename... P> struct TCTup; template <> struct TCTup<> { }; template <typename A, typename... P> struct TCTup<A, P...> { A m_a; TCTup<P...> m_r; template <typename X, typename... Y> TCTup(X &&_x, Y &&..._y) : m_a(static_cast<X &&>(_x)), m_r(static_cast<Y &&>(_y)...) {} }; template <typename T, typename F, typename P> struct TCCallT { F m_f; T m_Actor; P m_Params; };
struct CAwait { void const *m_p[2]; CAwait(CAwait const &); CAwait(); }; template <typename F> CAwait fg_OnR(PART F &&_f); template <typename F> F &&fg_Same(PART F &&_f); template <typename T> struct TCVec { OWNED T *m_p; PART T const &operator [] (int _i) const; }; inline TCVec<CS> g_Vec; CS const &fg_First(PART TCVec<CS> const &_v); struct CNd { CNd *m_pNext; }; inline CNd g_Node; CNd const &fg_Next(PART CNd const &_n); struct CTwo { int m_a, m_b; }; inline CTwo g_aTwo[2]; int const &fg_A(PART CTwo const &_t); struct COpt { CS m_s; PART CS const &f_Get(PART CS const &_d) const; }; DMibStaticStorage CS const &fg_Default(); CS const &fg_Undeclared();
struct CAddr { int m_n; }; struct CBuf { PART unsigned char *f_GetArray() const; unsigned char *m_p; };
struct CAll { int m_n; WORD int const &f_Of() const; static int const &fs_Of(WORD CAll const &_a); }; inline CAll g_All; struct CHeld { static CS ms_S; static thread_local CS ms_T; CS *m_p; CS m_S; }; inline CHeld g_Held; inline CS &g_rS = g_Changes;
struct CObj { int m_V; mutable CS mp_G; CS m_S; CObj *m_pNext; COpt m_Opt; CS &m_rS; CAll m_All; OWNED CS *m_pOwned; TCVec<CS> m_V2; CObj();
	// the object, or a part of it
	WORD CObj const &a01() const { return *this; } // C
	WORD CS const &a02() const { return m_S; } // C
	WORD CS const &a03() const { return mp_G; } // C a mutable member
	WORD CS const *a04() const { return nullptr; } // C
	WORD CS const &a05() const { return m_V2[1]; } // C an entry of its own
	WORD CS const &a06() const { return *m_pOwned; } // C what it owns
	WORD CS const &a07() const { return m_rS; } // W a reference
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'a07' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &a08() const { return m_pNext->m_S; } // W another object
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'a08' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &a09() const { CS l; return l; } // W a local
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'a09' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:44: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it only in what ends no later than 'l'
	WORD CS const &a10(CS const &_x) const { return _x; } // W a parameter that isn't declared
// CHECK-MESSAGES-ON: :[[@LINE-1]]:50: warning: '_x' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'a10' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &a11(bool _b) const { CS const *p = &m_S; if (_b) p = &gc_Empty; return *p; } // C by a local
	WORD CS const &a12(bool _b, CS const &_x) const { CS const *p = &m_S; if (_b) p = &_x; return *p; } // W by a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:96: warning: '_x' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:96: warning: 'a12' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	// static storage
	WORD CS const &b01() const { if (m_V) return gc_Empty; return m_S; } // C
	WORD CS const &b02() const { static CS s_S; return m_Opt.f_Get(s_S); } // C
	WORD CS const &b03() const { static CS s_S; return s_S; } // C a static local
	WORD char const *b04() const { return "text"; } // C
	WORD CS const &b05() const { return fg_Default(); } // C declared so
	WORD CTwo const &b06() const { return g_aTwo[1]; } // C an element of a global array
	WORD int const &b07() const { return fg_A(g_aTwo[0]); } // C by a function, of what holds everything by value
	WORD CS const &b08() const { return CHeld::ms_S; } // C a static member
	WORD CS const &b09() const { return g_Held.m_S; } // C in a global by value
	WORD CS const &b10() const { return m_V ? m_S : gc_Empty; } // C
	WORD CS const &c01() const { return g_Vec[1]; } // W an entry of a global container, which ends when that changes
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c01' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c02() const { return fg_First(g_Vec); } // W the same by a function
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c02' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CNd const &c03() const { return fg_Next(g_Node); } // W right (known): the declaration gives a part of the node, not what that leads to
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'c03' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c04() const { return *g_pS; } // W what a global pointer leads to
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c04' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c05() const { return *g_Held.m_p; } // W the same in a global object
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c05' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c06() const { return *g_Vec.m_p; } // W what a global object owns
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c06' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c07() const { return g_tl; } // W a thread's
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c07' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c08() const { thread_local CS s_S; return s_S; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'c08' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c09() const { return CHeld::ms_T; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c09' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c10() const { return fg_Undeclared(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c10' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c11() const { return g_rS; } // W a global reference: what it is bound to isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'c11' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c12() const { static CS const &s_r = *g_pS; return s_r; } // W the same of a static local
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'c12' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	WORD CS const &c13() const { static CS const *s_p = &gc_Empty; return *s_p; } // W a static pointer
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'c13' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	// by a function that is declared the same
	WORD int const &d01() const { return m_All.f_Of(); } // C
	WORD int const &d02() const { return g_All.f_Of(); } // C
	WORD int const &d03() const { CAll l; return l.f_Of(); } // W a local's
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'd03' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:47: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
	WORD int const &d04() const { return CAll::fs_Of(m_All); } // C
	PART int const &d05() const { return m_All.f_Of(); } // W it can have static storage, which is no part
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'd05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	WORD int const &d06() const { return m_pNext->m_All.f_Of(); } // W another object's
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'd06' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
	DMibReturnsReachable() int const &d07() const { return m_pNext->m_All.f_Of(); } // C reached, or static
	DMibStaticStorage int const &d08() const { return m_All.f_Of(); } // W it can be a part
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'd08' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may not; return only what a variable of static storage duration is, or null
	// held by a result
	WORD CAwait e01() const { return fg_OnR([this] { return m_V; }); } // C
	WORD CAwait e02() const { return fg_OnR([&r = gc_Empty] { return r.f_IsEmpty(); }); } // C
	WORD CAwait e03() const { int l = 1; return fg_OnR([this, &l] { return m_V + l; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'e03' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:53: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
	WORD TCCall<CS const &, int> e04(bool _b) const { return {1, m_S, {}}; } // C
	WORD TCCall<CS const &, int> e05(bool _b) const { return {1, gc_Empty, {}}; } // C
	WORD TCCall<CS const &, int> e06(bool _b) const { CS l; return {1, l, {}}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'e06' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:69: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
};
// a parameter
CS const &f01(WORD CS const &_x) { static CS s_S; return _x.f_IsEmpty() ? s_S : _x; } // C
CS const &f02(WORD CS const &_x, CS const &_y) { return _x.f_IsEmpty() ? _y : _x; } // W another
// CHECK-MESSAGES-ON: :[[@LINE-1]]:57: warning: '_y' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'f02' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
CS const &f03(WORD CS const &_x, WORD CS const &_y) { return _x.f_IsEmpty() ? _y : _x; } // C
CS const &f04(WORD CS const *_p) { return _p ? *_p : gc_Empty; } // C
// beside another word: one that is declared DMibReturnsPart() is read as declared so too
CS const &f05(PART CS const &_x, WORD CS const &_y) { return _x.f_IsEmpty() ? _y : _y.f_IsEmpty() ? _x : gc_Empty; } // C
CS const &f06(PART CS const &_x, WORD CS const &_y, CS const &_z) { return _x.f_IsEmpty() ? _y : _z; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:76: warning: '_z' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: 'f06' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here may be ne{{.*}}
CS const &f07(DMibReturnsReachable() CObj const &_x, WORD CS const &_y) { return _y.f_IsEmpty() ? _x.m_rS : _y; } // C each by its own word
CS const &f08(DMibReturnsReachable() CObj const &_x, WORD CObj const &_y) { return _x.m_V ? _x.m_S : _y.m_rS; } // W what the other only leads to
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'f08' is declared to return a part of, or what is reachable from, what it is given (DMibReturnsPartOrStatic, DMibReturnsReachable), but what it return{{.*}}
// where it says nothing
WORD CS const &g01(); // W no object
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'g01' is declared to return a part of the object it is called on, or an object with static storage (DMibReturnsPartOrStatic), but it is called on no o{{.*}}
WORD int g02(); // W no object
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'g02' is declared to return a part of the object it is called on, or an object with static storage (DMibReturnsPartOrStatic), but it is called on no o{{.*}}
struct CMisuse { WORD int f_Number() const; // W a number refers to nothing
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'f_Number' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but it returns 'int', which can't refer to anything
	WORD static CS const &fs_S(); // W no object
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'fs_S' is declared to return a part of the object it is called on, or an object with static storage (DMibReturnsPartOrStatic), but it is called on no {{.*}}
	WORD CS const &f_Deleted() const = delete; // W no body
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'f_Deleted' is declared DMibReturnsPartOrStatic, but has no body of its own to verify, being defaulted or deleted, which is a misuse: it credits nothing
	CS const &f_Later() const; WORD int m_n; // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_n' is declared with an annotation ('malterlib-returns-part-or-static') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written
	WORD virtual CS const &f_Virtual() const; PART virtual CS const &f_VirtualPart() const; virtual CS const &f_VirtualNone() const; };
WORD CS const &CMisuse::f_Later() const { return gc_Empty; } // W not where it is first declared
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'f_Later' or one of its parameters is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), here,{{.*}}
int g03(WORD CS const &_x); // W a number
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_x' is declared to be what 'g03' returns a part of, or an object with static storage (DMibReturnsPartOrStatic), but 'g03' returns 'int', which can't refer to anything
CS const &g04(WORD int _x); // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_x' is declared to be what 'g04' returns a part of, or an object with static storage (DMibReturnsPartOrStatic), but it is 'int' by value, which what {{.*}}
CS const &g05(WORD NOTBACK CS const &_x); // W both
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_x' is declared both to be what 'g05' returns a part of, or an object with static storage (DMibReturnsPartOrStatic), and not to be given back (DMibNo{{.*}}
struct COverride : CMisuse { WORD CS const &f_Virtual() const override; // C
	WORD CS const &f_VirtualPart() const override; // W the other word there
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'f_VirtualPart' isn't declared to return a part of what it is given (DMibReturnsPart) as 'f_VirtualPart', which it overrides, is; declare them the same
// CHECK-MESSAGES: :[[@LINE-2]]:17: warning: 'f_VirtualPart' isn't declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), as 'f_VirtualPart', which it overrides, is; declare them the same
	WORD CS const &f_VirtualNone() const override; }; // W none there
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'f_VirtualNone' isn't declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), as 'f_VirtualNone', which it overrides, is; declare them the same
inline void g06() { auto l = [] WORD () -> CS const & { return gc_Empty; }; (void)l; } // W a closure's own object
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a lambda is declared to return a part of the object it is called on, or an object with static storage (DMibReturnsPartOrStatic), which on a lambda is {{.*}}
inline void g07() { auto l = [] (WORD CS const &_x) -> CS const & { return _x.f_IsEmpty() ? gc_Empty : _x; }; CS k; l(k); } // C its parameter
inline void g08() { auto l = [] (WORD CS const &_x, CS const &_y) -> CS const & { return _x.f_IsEmpty() ? _y : _x; }; CS k; l(k, k); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:90: warning: '_y' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'operator()' is declared to return a part of what it is given, or an object with static storage (DMibReturnsPartOrStatic), but what it returns here ma{{.*}}
