// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibReturnsPart() where the framework's true words were rejected (R402 (b), R407): an aggregate that holds a reference to the object, a
// mutable member, an object in a buffer of bytes, a closure that holds the object. What has static storage is no part of anything: that is
// DMibReturnsPartOrStatic() (mal250-returns-part-or-static). W: reported; C: clean.
#include "malterlib-actor-phase.h"
#define PART DMibReturnsPart()
namespace std { enum class byte : unsigned char { }; }
#define KEEPS DMibKeepsArgument
#define OWNED [[clang::annotate("malterlib-owned-part")]]
struct CS { CS(); CS(CS const &); ~CS(); CS &operator = (CS const &); char *m_p; bool f_IsEmpty() const; }; CS fg_MakeS(); inline CS const gc_Empty; inline CS g_Changes; inline CS const *g_pS; thread_local CS g_tl; struct CObj; inline CObj const *g_pO; void fg_Lock();
template <typename... P> struct TCPar { }; template <typename A, typename... P> struct TCPar<A, P...> { A m_a; TCPar<P...> m_r; }; template <typename T, typename F, typename... P> struct TCCall { F m_f; T m_Actor; TCPar<P &...> m_Params; }; template <typename... P> struct TCTup; template <> struct TCTup<> { }; template <typename A, typename... P> struct TCTup<A, P...> { A m_a; TCTup<P...> m_r; template <typename X, typename... Y> TCTup(X &&_x, Y &&..._y) : m_a(static_cast<X &&>(_x)), m_r(static_cast<Y &&>(_y)...) {} }; template <typename... P> struct TCTupK; template <> struct TCTupK<> { }; template <typename A, typename... P> struct TCTupK<A, P...> { A m_a; TCTupK<P...> m_r; template <typename X, typename... Y> TCTupK(DMibKeepsArgument X &&_x, DMibKeepsArgument Y &&..._y) : m_a(static_cast<X &&>(_x)), m_r(static_cast<Y &&>(_y)...) {} }; template <typename T, typename F, typename P> struct TCCallT { F m_f; T m_Actor; P m_Params; };
struct CAwait { void const *m_p[2]; CAwait(CAwait const &); CAwait(); }; template <typename F> CAwait fg_OnR(PART F &&_f); template <typename F> F &&fg_Same(PART F &&_f); template <typename T> struct TCVec { OWNED T *m_p; PART T const &operator [] (int _i) const; }; inline TCVec<CS> g_Vec; CS const &fg_First(PART TCVec<CS> const &_v); struct CNd { CNd *m_pNext; }; inline CNd g_Node; CNd const &fg_Next(PART CNd const &_n); struct CTwo { int m_a, m_b; }; inline CTwo g_aTwo[2]; int const &fg_A(PART CTwo const &_t); struct COpt { CS m_s; PART CS const &f_Get(PART CS const &_d) const; }; DMibStaticStorage CS const &fg_Default(); CS const &fg_Undeclared();
struct CAddr { int m_n; }; struct CBuf { PART unsigned char *f_GetArray() const; unsigned char *m_p; };
struct CHoldP { CS const *m_p; DMibUnverified PART CS const &f_Of() const { return *m_p; } }; struct CRf { CS const &m_r; }; struct CRf2 { CRf m_f; };
struct CObj { int m_V; mutable CS mp_G; mutable bool m_bF; CS m_S; CS const *m_pOther; CObj *m_pNext; CBuf m_Data; alignas(8) unsigned char m_a[32]; alignas(8) char m_ac[32]; alignas(8) std::byte m_ab[32]; NMib::NContainer::TCVector<unsigned char> m_Bytes; mutable CHoldP mp_H; struct CIn { CHoldP m_h; }; mutable CIn mp_In; mutable TCVec<CS> mp_V; mutable CTwo mp_T; COpt m_Opt; CS &m_rS; OWNED mutable CS *mp_pOwned; mutable CS *mp_pPlain; CObj(); int f_N() const;
	// an aggregate
	template <typename F, typename... P> PART TCCall<CObj const &, F, P...> a01(F _f, PART P &&..._p) const { return TCCall<CObj const &, F, P...>{.m_f = _f, .m_Actor{*this}, .m_Params{_p...}}; } // C
	template <typename F> PART TCCall<CObj const &, F> a02(F _f) const { return {_f, *this, {}}; } // C a member's or a function's name beside it
	template <typename F> PART TCCall<CObj const &, F> a03(F _f) const { return {_f, *m_pNext, {}}; } // W of another object
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'a03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	template <typename F> PART TCCall<CObj const &, F, int> a04(F _f) const { int l = 1; return {_f, *this, {l}}; } // W beside it a local
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'a04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:107: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
	template <typename F> PART TCCall<CObj const &, F, int> a05(F _f, int _n) const { return {_f, *this, {_n}}; } // W a parameter by value is a local
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'a05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:104: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where {{.*}}
	template <typename F> PART TCCall<CObj const &, F> a06(F _f) const { CObj l; return {_f, l, {}}; } // W a local
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'a06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:91: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
	template <typename F, typename A> PART TCCall<A const &, F> a07(F _f, A const &_a) const { return {_f, _a, {}}; } // W a parameter alone: nothing of the object
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'a07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:105: warning: '_a' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
	template <typename F, typename... P> PART TCCallT<CObj const &, F, TCTup<P &...>> a08(F _f, PART P &..._p) const { return {_f, *this, TCTup<P &...>(_p...)}; } // W by a written constructor that doesn't declare what it holds
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'a08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	template <typename F, typename... P> PART TCCallT<CObj const &, F, TCTupK<P &...>> a08k(F _f, PART P &..._p) const { return {_f, *this, TCTupK<P &...>(_p...)}; } // C by one that does
	PART TCCall<CObj const &, CS const *> a09(PART CS const *_p) const { return {_p, *this, {}}; } // C what a parameter points to, declared too
	PART TCCall<CObj const &, CS const *> a11(CS const *_p) const { return {_p, *this, {}}; } // W a parameter that isn't declared
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'a11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:74: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
	template <typename F, typename... P> PART TCCall<CObj const &, F, P...> a12(F _f, P &&..._p) const { return {_f, *this, {_p...}}; } // W what it is given beside it, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'a12' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART TCCall<CObj const &, CS const *> a10() const { return {g_pS, *this, {}}; } // W what a global pointer leads to
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'a10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	// a mutable member
	PART CS const &b01() const { if (!mp_G.f_IsEmpty()) return mp_G; mp_G = fg_MakeS(); return mp_G; } // C
	PART CS &b02() const { return mp_G; } // C
	PART CS const &b03() const { return m_pNext->mp_G; } // W of another object
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'b03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const *b04() const { return mp_pOwned; } // W a mutable pointer, which can be given another value
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'b04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const *b05() const { return mp_pPlain; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'b05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &b06() const { return m_rS; } // W a reference
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'b06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	// as another type
	PART CAddr const &c01() const { return *(CAddr const *)m_Data.f_GetArray(); } // W bytes of a class that isn't known to own them
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c02() const { return *reinterpret_cast<CAddr const *>(m_a); } // C
	PART CAddr const &c03() const { return reinterpret_cast<CAddr const &>(m_a[4]); } // C
	PART CAddr const &c04() const { return *reinterpret_cast<CAddr const *>(m_pNext); } // W an unrelated object
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c05() const { return **reinterpret_cast<CAddr *const *>(m_a); } // W what the bytes hold: a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const *c08() const { return (CAddr const *)((unsigned char const *)this - 8); } // W before the object
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const *c06(unsigned long _n) const { return reinterpret_cast<CAddr const *>(_n); } // W a number
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'c06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c07() const { unsigned char l[4] = {}; return *reinterpret_cast<CAddr const *>(l); } // W a local
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'c07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:66: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it only in what ends no later than 'l'
	PART int &c09() { return *(int *)&m_Bytes[0]; } // C bytes that an owner of the configuration owns
	PART CAddr const &c10() const { auto *p = m_a; return *(CAddr const *)p; } // C by a local
	PART CAddr const &c11() const { auto *p = m_a; ++p; return *(CAddr const *)p; } // W stepped in it
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'c11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const *c12() const { return (CAddr const *)m_a + 1; } // W stepped after it
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c12' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const *c13() const { auto *p = (CAddr const *)m_a; ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'c13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c14() const { return *reinterpret_cast<CAddr const *>(&m_V); } // W a number read as an object
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c14' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c15() const { return *reinterpret_cast<CAddr const *>(m_ac); } // W characters, not bytes
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c15' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c16() const { return *(CAddr const *)(unsigned char const *)&m_V; } // W its bytes are no buffer
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'c16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c17() const { auto *p = (unsigned char const *)&m_V; return *(CAddr const *)p; } // W the same by a local
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'c17' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c18(bool _b) const { return *(CAddr const *)(_b ? m_a : (unsigned char const *)&m_V); } // W one arm
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'c18' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAddr const &c19() const { return *reinterpret_cast<CAddr const *>(m_ab); } // C std::byte
	// a mutable member that refers to something else, by its own function
	PART CS const &g01() const { CS l; mp_H.m_p = &l; return mp_H.f_Of(); } // W a local
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'g01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &g02() const { return mp_V[0]; } // W an entry of a mutable owner
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART int const &g03() const { return fg_A(mp_T); } // C it holds everything by value
	PART CS const &g04() const { return mp_In.m_h.f_Of(); } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &g05() const { auto &r = mp_H; return r.f_Of(); } // W by a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'g05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &g06() const { return *mp_V.m_p; } // W what its pointer points to, though it is owned
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	// a closure
	PART CAwait d01() const { return fg_OnR([this] { return m_V; }); } // C
	PART CAwait d02() const { return fg_OnR([this, n = 1] { return m_V + n; }); } // C
	PART CAwait d03() const { int l = 1; return fg_OnR([this, &l] { return m_V + l; }); } // W a local beside it
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'd03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:53: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
	PART CAwait d04() const { int l = 1; return fg_OnR([&l] { return l; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'd04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:53: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
	PART CAwait d05() const { return fg_OnR([] { return 1; }); } // W nothing of it
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'd05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAwait d06() const { return fg_OnR([p = m_pNext] { return p->m_V; }); } // W another object
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'd06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART void const *d07() const { auto &&r = fg_Same([this] { return m_V; }); return &r; } // W the closure itself, a temporary
// CHECK-MESSAGES-ON: :[[@LINE-1]]:44: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:53: warning: 'd07' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in another object; keep it only in local variables, or {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:84: warning: 'd07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-4]]:84: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what is kept a variable of its own
	PART CAwait d08() const { CS l; return fg_OnR([this, r = CRf{l}] { return r.m_r.f_IsEmpty(); }); } // W an aggregate made in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'd08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAwait d09() const { CS l; return fg_OnR([this, r = CRf2{{l}}] { return r.m_f.m_r.f_IsEmpty(); }); } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'd09' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAwait d10() const { return fg_OnR([this, r = CRf{m_S}] { return r.m_r.f_IsEmpty(); }); } // C a part in it
	PART CAwait d11() const { return fg_OnR([this, &r = g_pO->m_S] { return r.f_IsEmpty(); }); } // W what a global pointer leads to
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'd11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAwait d12() const { return fg_OnR([this, &r = gc_Empty] { return r.f_IsEmpty(); }); } // C beside it what has static storage
	PART CAwait d13() const { return fg_OnR([&r = gc_Empty] { return r.f_IsEmpty(); }); } // W that alone is nothing of it
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'd13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	// several returns
	PART CAwait h01(bool _b) const { if (_b) return fg_OnR([this] { return m_V; }); return fg_OnR([this] { return m_V + 1; }); } // C
	PART CAwait h02(int _n) const { switch (_n) { case 1: return fg_OnR([this] { return m_V; }); } return fg_OnR([this] { return 1; }); } // C
	PART CAwait h03(bool _b) const { return _b ? fg_OnR([this] { return m_V; }) : fg_OnR([this] { return 1; }); } // C
	PART CAwait h04(int _n) const { for (int i = 0; i < _n; ++i) if (i == m_V) return fg_OnR([this] { return m_V; }); return fg_OnR([this] { return m_V + 1; }); } // C
	PART CAwait h05(bool _b) const { return _b ? fg_OnR([this] { return m_V; }) : fg_OnR([] { return 1; }); } // W one arm is nothing of it
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'h05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CAwait h06(bool _b) const {
		if (_b)
			return fg_OnR([this] { return m_V; }); // C
		return fg_OnR([] { return 1; }); // W the other of two
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'h06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	}
	// static storage
	PART CS const &e01() const { if (m_V) return gc_Empty; return m_S; } // W static storage is no part of the object
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'e01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e02() const { static CS s_S; return m_Opt.f_Get(s_S); } // W static storage is no part of the object
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'e02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e03() const { static CS s_S; return s_S; } // W static storage is no part of the object
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'e03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART char const *e04() const { return "text"; } // W static storage is no part of the object
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'e04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e05() const { return fg_Default(); } // W static storage is no part of the object
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'e05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e13() const { return g_Vec[1]; } // W an entry of a global vector, which ends when that changes
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'e13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e14() const { return fg_First(g_Vec); } // W the same by a function
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'e14' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CNd const &e15() const { return fg_Next(g_Node); } // W what a global node leads to, of its own type
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'e15' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CTwo const &e16() const { return g_aTwo[1]; } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'e16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART int const &e17() const { return fg_A(g_aTwo[0]); } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'e17' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e06() const { return *g_pS; } // W what a global pointer leads to
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'e06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e07() const { return g_tl; } // W a thread's
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'e07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e08() const { return fg_Undeclared(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'e08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e09(CS const &_x) const { return _x; } // W a parameter
// CHECK-MESSAGES-ON: :[[@LINE-1]]:50: warning: '_x' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'e09' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
	PART CS const &e10() const { CS l; return m_Opt.f_Get(l); } // W a local's, by one of two
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'e10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:44: warning: 'l' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
	PART CS const &e11() const { CS const *p = &static_cast<CS const &>(CS()); return *p; } // W a temporary
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:84: warning: 'e11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:84: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what is kept a variable of its own
	PART CS const &e12() const { thread_local CS s_S; return s_S; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'e12' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
CS const &f01(PART CS const &_x) { static CS s_S; return _x.f_IsEmpty() ? s_S : _x; } // W on a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'f01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
CS const &f02(PART CS const &_x, CS const &_y) { return _x.f_IsEmpty() ? _y : _x; } // W another parameter
// CHECK-MESSAGES-ON: :[[@LINE-1]]:57: warning: '_y' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'f02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
void fg_Free(); inline void u(CObj const &_o, CS &_s) { int n = 0; _o.a01(&CObj::m_V, n, _s); _o.a01(&fg_Free, n); _o.a01(1, _s); _o.a02(&CObj::f_N); _o.a02(&fg_Free); _o.a12(1, _s); _o.a03(1); _o.a04(1); _o.a05(1, 2); _o.a06(1); _o.a07(1, _s); _o.a08k(&CObj::m_V, n, _s); _o.a08(&CObj::f_N, n, _s); }
// One of the standard library holds what it is given, by the constructors of what it is made with.
namespace std { template <typename A> struct tuple1 { A m_a; tuple1(); tuple1(A const &); tuple1(tuple1 const &); template <typename X> tuple1(X &&_x); }; }
// A member that a written constructor makes, or a written copy copies: its declaration says nothing of what it puts there.
namespace NMember {
typedef unsigned char uint8; struct CSpan { uint8 const *m_pData; int m_n; }; extern uint8 const *g_pAny; using P8 = uint8 const *;
struct CWrC { CSpan m_s; CWrC() = default; CWrC(CWrC const &) : m_s{g_pAny, 1} {} }; struct CWrD { CSpan m_s; CWrD() : m_s{g_pAny, 1} {} }; struct CIn { CSpan m_s{g_pAny, 1}; }; struct CDef { CSpan m_s; CDef() = default; CDef(CDef const &) = default; CDef(CDef &&) = default; ~CDef() {} };
struct CDeepC { CWrC m_x; }; struct CDeepD { CWrD m_x; }; struct CBaseC : CWrC {}; struct CWrA { CSpan m_s; CWrA(int) : m_s{g_pAny, 1} {} }; struct CWrM { CSpan m_s; CWrM() = default; CWrM(CWrM &&) : m_s{g_pAny, 1} {} CWrM(CWrM const &) = default; };
template <typename T> struct TH { T m_c; CSpan m_t; };
TH<CWrC> a01(DMibReturnsPart() P8 _p) { TH<CWrC> S{{}, CSpan{_p, 1}}; return TH<CWrC>(S); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'a01' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CWrC> a02(DMibReturnsPart() P8 _p) { return TH<CWrC>{{}, CSpan{_p, 1}}; } // C
TH<CWrD> a03(DMibReturnsPart() P8 _p) { return TH<CWrD>{{}, CSpan{_p, 1}}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'a03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CIn> a04(DMibReturnsPart() P8 _p) { return TH<CIn>{{}, CSpan{_p, 1}}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'a04' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CDef> a05(DMibReturnsPart() P8 _p) { return TH<CDef>{{}, CSpan{_p, 1}}; } // C
TH<CDef> a06(DMibReturnsPart() P8 _p) { TH<CDef> S{{}, CSpan{_p, 1}}; return TH<CDef>(S); } // C
TH<CDeepC> a07(DMibReturnsPart() P8 _p) { TH<CDeepC> S{{}, CSpan{_p, 1}}; return TH<CDeepC>(S); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'a07' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CDeepD> a08(DMibReturnsPart() P8 _p) { return TH<CDeepD>{{}, CSpan{_p, 1}}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'a08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CBaseC> a09(DMibReturnsPart() P8 _p) { TH<CBaseC> S{{}, CSpan{_p, 1}}; return TH<CBaseC>(S); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'a09' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CWrA> a10(DMibReturnsPart() P8 _p) { return TH<CWrA>{CWrA(1), CSpan{_p, 1}}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'a10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CWrM> a11(DMibReturnsPart() P8 _p) { TH<CWrM> S{{}, CSpan{_p, 1}}; return static_cast<TH<CWrM> &&>(S); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'a11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CWrC> a12(DMibReturnsPart() P8 _p) { TH<CWrC> S{{}, CSpan{_p, 1}}; auto f = [&] { return S; }; return f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'a12' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CWrC> a13(DMibReturnsPart() P8 _p, bool _b) { TH<CWrC> S{{}, CSpan{_p, 1}}; if (_b) return TH<CWrC>(S); return TH<CWrC>{{}, CSpan{_p, 2}}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'a13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:115: warning: 'a13' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<CWrC> a14(DMibReturnsPart() P8 _p) { TH<CWrC> S{{}, CSpan{_p, 1}}; return S; } // W the copy that is chosen, though it can be left out
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'a14' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<std::tuple1<CSpan>> a15(DMibReturnsPart() P8 _p) { return TH<std::tuple1<CSpan>>{std::tuple1<CSpan>(CSpan{_p, 2}), CSpan{_p, 1}}; } // W known: right, but what a temporary that is given by reference holds is not followed
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'a15' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<std::tuple1<CSpan>> a16(DMibReturnsPart() P8 _p) { return TH<std::tuple1<CSpan>>{std::tuple1<CSpan>(CSpan{g_pAny, 2}), CSpan{_p, 1}}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'a16' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<std::tuple1<CSpan>> a17(DMibReturnsPart() P8 _p) { return TH<std::tuple1<CSpan>>{{}, CSpan{_p, 1}}; } // C
TH<std::tuple1<CWrD>> a18(DMibReturnsPart() P8 _p) { return TH<std::tuple1<CWrD>>{{}, CSpan{_p, 1}}; } // W what it is made with
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'a18' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
TH<std::tuple1<CSpan>> a19(DMibReturnsPart() P8 _p) { TH<std::tuple1<CSpan>> S{{}, CSpan{_p, 1}}; return S; } // C
TH<std::tuple1<CWrC>> a20(DMibReturnsPart() P8 _p) { TH<std::tuple1<CWrC>> S{{}, CSpan{_p, 1}}; return S; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'a20' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it names (the pa{{.*}}
}
