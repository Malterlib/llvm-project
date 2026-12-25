// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// DMibOnlyCompared, and what a comparer of a container is given: no address of it leaves the body, by the flow engine
// (CFlowEngine::leavesBody), at the default options too. W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NContainer;
// (The word as the check knows it; the framework doesn't declare it yet.)
#define ONLY [[clang::annotate("malterlib-only-compared")]]
#define RUNS DMibRunsGivenFunctionInPlace
#define GIVEN [[clang::annotate("malterlib-entry-comparer")]]
struct CE { int m_V; int *m_p; NMib::NStr::CStr m_s; int f_Get() const; bool operator < (CE const &) const; bool operator == (CE const &) const; operator int const * () const; bool f_Less(CE const &_o) const; };
int fg_Cmp(CE const &_a, CE const &_b); int fg_StrCmp(int const *_a, int const *_b); int fg_CmpO(ONLY CE const &_a, ONLY CE const &_b); void fg_XE(CE &_e); inline CE const *g_pE; inline CE *g_pX; inline int *g_pn; inline CE g_C;

// Seventeen that only compare.
struct R1 { bool operator () (CE const &_a, CE const &_b) const { return _a < _b; } }; // C
struct R2 { bool operator () (CE const &_a, CE const &_b) const { return _a.m_V < _b.m_V; } }; // C
struct R3 { bool operator () (CE const &_a, CE const &_b) const { return _a.f_Get() < _b.f_Get(); } }; // C a const function that gives a number
struct R4 { bool operator () (CE const &_a, CE const &_b) const { return fg_Cmp(_a, _b) < 0; } }; // C given to const
struct R5 { bool operator () (CE const &_a, CE const &_b) const { return fg_StrCmp((int const *)_a, (int const *)_b) < 0; } }; // C
struct R6 { bool operator () (CE const &_a, CE const &_b) const { if (auto c = _a.m_V - _b.m_V; c != 0) return c < 0; return _a.m_s < _b.m_s; } }; // C a difference
struct R7 { bool operator () (CE const &_a, CE const &_b) const { auto &l = _a.m_s; auto &r = _b.m_s; return l < r; } }; // C a local name
struct R8 { bool operator () (CE const &_a, CE const &_b) const { return _a.f_Less(_b); } }; // C
struct R9 { bool operator () (CE const &_a, CE const &_b) const { return fg_CmpO(_a, _b) < 0; } }; // C
struct RA { bool operator () (CE const *_a, CE const *_b) const { return _a->m_V < _b->m_V; } }; // C
struct RB { bool operator () (CE const *_a, CE const *_b) const { return *_a < *_b; } }; // C
struct RC { bool operator () (CE const &_a, CE const &_b) const { return &_a < &_b; } }; // C by address
struct RD { bool operator () (CE const &_a, CE const &_b) const { return _a.m_V + 1 < _b.m_V; } }; // C
struct RE { bool operator () (CE const &_a, CE const &_b) const { bool b = _a.m_V < _b.m_V; return b; } }; // C
struct RF { bool operator () (CE const &_a, CE const &_b) const { int v = _a.m_V; return v < _b.m_V; } }; // C a number copied
struct RG { bool operator () (int const &_a, int const &_b) const { return _a % 10 < _b % 10; } }; // C
struct RH { bool operator () (CE const &_a, CE const &_b) const { return (_a.m_V ? _a.m_V : 3) < _b.m_V; } }; // C

// Ones that keep an address of what they are given.
struct K1 { bool operator () (CE const &_a, CE const &_b) const { g_pE = &_a; return true; } }; // W in a global
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:74: warning: '_a' of 'operator()' is given to a comparer of a container, which only compares it, but its address is kept here in 'g_pE', which never ends; only compare it
// CHECK-MESSAGES-ON: :[[@LINE-2]]:74: warning: '_a' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
struct K2 { template <typename A, typename B> static bool operator () (A &&_a, B &&_b) { g_pE = &_a; return _a == _b; } }; // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_a' of 'operator()<CE &, CE &>' is given to a comparer of a container, which only compares it, but its address is kept here in 'g_pE', which never ends; only compare it
struct K5 { CE const **m_pp; bool operator () (CE const &_a, CE const &_b) const { *m_pp = &_a; return true; } }; // W by its own pointer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:92: warning: '_a' of 'operator()' is given to a comparer of a container, which only compares it, but its address is kept here in another object; only compare it
// CHECK-MESSAGES-ON: :[[@LINE-2]]:92: warning: '_a' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
struct K6 { mutable CE const *m_p; bool operator () (CE const &_a, CE const &_b) const { m_p = &_a; return true; } }; // W in a member
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:96: warning: '_a' of 'operator()' is given to a comparer of a container, which only compares it, but its address is kept here in 'm_p'; only compare it
// CHECK-MESSAGES-ON: :[[@LINE-2]]:96: warning: '_a' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
struct K9 { bool operator () (CE const &_a, CE const &_b) const { static CE const *s_q = &_a; return s_q != nullptr; } }; // W in a static local
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:90: warning: '_a' of 'operator()' is given to a comparer of a container, which only compares it, but its address is kept here in 's_q', which never ends; only compare it
// CHECK-MESSAGES-ON: :[[@LINE-2]]:90: warning: '_a' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
struct KN { bool operator () (CE &_a, CE &_b) const { g_pE = &_a; return true; } }; // W not to const
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_a' of 'operator()' is given to a comparer of a container, which only compares it, but its address is kept here in 'g_pE', which never ends; only compare it
struct KG { bool operator () (CE &_a, CE &_b) const { fg_XE(_a); return true; } }; // W given to one that tells nothing
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_a' of 'operator()' is given to a comparer of a container, which only compares it, but its address is given here to parameter 1 of 'fg_XE', which doesn't declare so; only compare it
struct KU { bool operator () (CE const &_a, CE const &_b) const { static CE const *s_q; s_q = &_b; return true; } }; // W the second
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:95: warning: '_b' of 'operator()' is given to a comparer of a container, which only compares it, but its address is kept here in 's_q', which never ends; only compare it
// CHECK-MESSAGES-ON: :[[@LINE-2]]:95: warning: '_b' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
struct KB : KN { }; // (its base's operator)
struct KK { CE &operator () (CE &_e) const { return _e; } }; // C its key, which the container's function has that calls it
// Not told yet: what it HOLDS (the content), and what is WRITTEN by it (a question of its own).
struct K3 { bool operator () (CE const &_a, CE const &_b) const { g_pn = _a.m_p; return true; } }; // C ? content
struct K4 { bool operator () (CE const &_a, CE const &_b) const { g_C = _a; return true; } }; // C ? content
struct K8 { bool operator () (CE const &_a, CE const &_b) const { *_a.m_p = 2; return true; } }; // C ? written by it
template <typename T> struct DMibEntryContainer(T) TCLo { T *mp_p; template <typename F> DMibKeepsEntries void f_Look(RUNS GIVEN F &&_f); };
inline void u(TCLo<CE> &_l, CE &_e, CE const **_pp) { _l.f_Look(R1()); _l.f_Look(R2()); _l.f_Look(R3()); _l.f_Look(R4()); _l.f_Look(R5()); _l.f_Look(R6()); _l.f_Look(R7()); _l.f_Look(R8()); _l.f_Look(R9()); _l.f_Look(RA()); _l.f_Look(RB()); _l.f_Look(RC()); _l.f_Look(RD()); _l.f_Look(RE()); _l.f_Look(RF()); _l.f_Look(RG()); _l.f_Look(RH());
	_l.f_Look(K1()); _l.f_Look(K2()); K2()(_e, _e); _l.f_Look(K3()); _l.f_Look(K4()); _l.f_Look(K5{_pp}); _l.f_Look(K6()); _l.f_Look(K8()); _l.f_Look(K9()); _l.f_Look(KN()); _l.f_Look(KG()); _l.f_Look(KB()); _l.f_Look(KK()); _l.f_Look(KU()); }

// Who compares is told by a declaration, not by what a class can be called with (R353 (b)): not an element, nor what is run in place.
struct H1 { CE *mp_pLast; bool operator () (CE &_m) { mp_pLast = &_m; return true; } }; // C a handler that remembers its message
struct H2 { int operator () (CE &_m) { fg_XE(_m); return 1; } }; // C one that hands it on
struct H3 { CE *mp_pLast; bool operator () (CE &_a, CE &_b) { mp_pLast = &_a; return true; } }; // C given to a function that doesn't say that it compares by it
struct H4 { CE *mp_pLast; bool operator () (CE &_a, CE &_b) { mp_pLast = &_a; return true; } }; // W the twin: by pointer to one that does
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_a' of 'operator()' is given to a comparer of a container, which only compares it, but its address is kept here in 'mp_pLast'; only compare it
template <typename F> void fg_Each(RUNS F &&_f); void fg_By(GIVEN H4 *_p); void fg_ByF(GIVEN bool (*_pf)(CE &, CE &)); // (a pointer to a function: nothing is asked)
inline void w(TCLo<H1> &_a, TCMap<int, H2> &_c, TCLinkedList<H2> &_d) { _a.f_Look(R1()); fg_Each(H3()); _c.f_Clear(); _d.f_Clear(); }

// The word on a parameter.
void b01(ONLY CE *_k, CE *_o) { if (_k == _o || !_k || _k < _o) g_pn = nullptr; } // C compared
void b03(ONLY CE *_k) { g_pX = _k; } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '_k' of 'b03' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give it only to a parameter that is declared so or to const
void b04(ONLY CE *_k) { fg_XE(*_k); } // W given to one that tells nothing
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_k' of 'b04' is declared to be only compared (DMibOnlyCompared), but its address is given here to parameter 1 of 'fg_XE', which doesn't declare so; c{{.*}}
void b05(ONLY CE *_k) { b01(_k, nullptr); } // C given to one that is declared so
void b06(ONLY CE *_k) { auto l = [&] { return _k == nullptr; }; l(); } // C in a closure
void b07(ONLY CE *_k) { [&] { g_pX = _k; }(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_k' of 'b07' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give it only to a parameter that is declared so or to const
CE *b08(ONLY CE *_k) { return _k; } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_k' of 'b08' is declared to be only compared (DMibOnlyCompared), but its address is returned here; compare it, or give it only to a parameter that is declared so or to const
void b09(ONLY CE *_k) { throw _k; } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_k' of 'b09' is declared to be only compared (DMibOnlyCompared), but its address is thrown here; compare it, or give it only to a parameter that is declared so or to const
void b10(ONLY CE &_k) { static CE *s_p; s_p = &_k; } // W in a static
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_k' of 'b10' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 's_p', which never ends; compare it, or give it only to a parameter that is declared so or to const
void b11(ONLY CE *_k) { CE *q = _k; _k = nullptr; g_pX = q; } // W the parameter is given another value later
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_k' of 'b11' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give it only to a parameter that is declared so or to const
void b12(ONLY CE *_k, CE *_o) { _k = _o; g_pX = _k; } // C it isn't what was given any more
void b13(ONLY CE *_k) { static unsigned long s_n; s_n = (unsigned long)_k; } // W as a number
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_k' of 'b13' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 's_n', which never ends; compare it, or give it only to a parameter that is declared so or to const
void b14(ONLY CE *_k) { CE *a[2] = {_k, nullptr}; struct { CE *m_q; } s; s.m_q = a[0]; g_pX = s.m_q; } // W by an array and a member of a local
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_k' of 'b14' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give it only to a parameter that is declared so or to const
void b15(ONLY CE *_k) { auto c = [q = _k] { g_pX = q; }; c(); } // W by an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_k' of 'b15' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give it only to a parameter that is declared so or to const
struct CMade { CE *m_p; CMade(ONLY CE *_k) : m_p(_k) { } }; // W in the object that is made
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_k' of 'CMade' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'm_p'; compare it, or give it only to a parameter that is declared so or to const
void b16(ONLY CE *_k); void b16(CE *_k) { g_pX = _k; } // W the word on the first declaration
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_k' of 'b16' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give it only to a parameter that is declared so or to const
inline auto g_f = [](ONLY CE &_k) { g_pX = &_k; return true; }; // W a closure's own parameter
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_k' of 'operator()' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give{{.*}}
void b17(ONLY CE *_k) { static void *s_p = &&m; goto *s_p; m: g_pX = _k; } // W a body that isn't analysed, which is said
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: '_k' of 'b17' is declared to be only compared (DMibOnlyCompared), but the body isn't analysed: the address of a label; nothing holds it to that
// CHECK-MESSAGES-ON: :[[@LINE-2]]:44: warning: 'b17' is not analysed by the malterlib checks because it uses the address of a label; nothing in it is verified or credited (DMibKeepsArgument)
// Not told yet: a block, a class of the body, a number by an array, storage that is shared, bytes.
void e01(ONLY CE *_k) { ^{ g_pX = _k; }(); } // W in a block that is called there
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_k' of 'e01' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give it onl{{.*}}
void e02(ONLY CE *_k) { struct CL { CE *m_q; void f() { g_pX = m_q; } }; CL l{_k}; l.f(); } // C ?
void e03(ONLY CE *_k) { unsigned long n = (unsigned long)_k; static unsigned long s_a[2]; s_a[1] = n; } // C ?
void e04(ONLY CE *_k) { union { CE *m_q; unsigned long m_n; } u; u.m_q = _k; static unsigned long s_n; s_n = u.m_n; } // C ?
void e05(ONLY CE *_k) { static char s_b[8]; __builtin_memcpy(s_b, &_k, sizeof(_k)); } // C ?
struct CBase { virtual bool g(ONLY CE &_k) = 0; }; struct CDer : CBase { bool g(CE &_k) override { g_pE = &_k; return false; } }; // W an override inherits the word
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_k' of 'g' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pE', which never ends; compare it, or give it only to a parameter that is declared so or to const
// To what the function is given to run in place, and what that gives.
struct FC { CE &operator () (CE &_e) const; bool operator () (CE &_a, CE &_b) const; };
template <typename F> bool c01(RUNS F &&_f, ONLY CE &_k, ONLY CE &_l) { return _f(_k, _l); } // C
template <typename F> decltype(auto) c02(RUNS F &&_f, ONLY CE &_k) { return _f(_k); } // C whose callers follow it
template <typename F> void c03(RUNS F &&_f, ONLY CE &_k) { g_pX = &_f(_k); } // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_k' of 'c03<FC>' is declared to be only compared (DMibOnlyCompared), but its address is kept here in 'g_pX', which never ends; compare it, or give it{{.*}}
template <typename F> bool c04(F &&_f, ONLY CE &_k) { return _f(_k, _k); } // W it doesn't say that it runs it in place
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_k' of 'c04<FC>' is declared to be only compared (DMibOnlyCompared), but its address is given here to parameter 1 of 'operator()', which doesn't decl{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: '_k' of 'c04<FC>' is declared to be only compared (DMibOnlyCompared), but its address is given here to parameter 2 of 'operator()', which doesn't decl{{.*}}
template <typename T> struct TCRef { T &m_r; TCRef(DMibKeepsArgument T &_r) : m_r(_r) { } operator T & () { return m_r; } };
template <typename F> decltype(auto) c05(RUNS F &&_f, ONLY CE &_k) { return _f(TCRef<CE>(_k)); } // C by an object that keeps it
CE &c06(ONLY CE &_k) { return TCRef<CE>(_k); } // W the same, returned
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_k' of 'c06' is declared to be only compared (DMibOnlyCompared), but its address is returned here; compare it, or give it only to a parameter that is declared so or to const
inline void v(CE &_e) { c01(FC(), _e, _e); c02(FC(), _e); c03(FC(), _e); c04(FC(), _e); c05(FC(), _e); }
DMibUnverified void d01(ONLY CE *_k) { g_pX = _k; } // C taken as declared
