// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure in place is lowered into its maker at each of its runs: its results, parameters and captures are the maker's values, a copy
// it captures is a variable of the closure object, an awaited closure runs after other code can have run, and one held by a function
// object that is only called is in place. Each closure form has the verdict of its direct form (..d). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using namespace NMib;
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; }; struct CE { int m_V = 0; }; using CMap = NContainer::TCMap<int, CE>; using FI = TCFuture<int>;
inline CD g_D; inline CD const *g_p; inline CD const *g_q; bool fg_B(); FI fg_Wait();
struct CKeeper { CKeeper(DMibKeepsArgument CD const &_D) : m_p(&_D) {} CD const *m_p; };
struct CTwo { CKeeper m_k; int m_n; CD const *m_q = nullptr; };
struct CHolder { template <typename F> CHolder(DMibKeepsArgument F &&_f) {} void operator () () const; };
template <typename F> decltype(auto) fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
// A store into what outlives the local, in the body, by its parameter, by its result.
void a1() { CD L; auto l = [&] { g_p = &L; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a2() { CD L; auto l = [](CD const *_p) { g_p = _p; }; l(&g_D); l(&L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a3() { CD L; auto l = [](CD const *_p) { g_p = _p; }; l(&g_D); (void)L; } // C
void a4() { CD L; auto l = [&]() -> CD const * { return &L; }; g_p = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a5() { CD L; CKeeper K(L); auto l = [](CKeeper const &_k) { return _k.m_p; }; g_p = l(K); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// A pointer re-pointed before a run, and by a run.
void b1() { CD L; CD const *p = &g_D; auto l = [&] { g_p = p; }; p = &L; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b2() { CD L; CD const *p = &L; p = &g_D; auto l = [&] { g_p = p; }; l(); } // C
void b3() { CD L; CD const *p = &g_D; auto l = [&] { p = &L; }; l(); g_p = p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b4() { CD L; CD const *p = &g_D; fg_InPlace([&] { p = &L; }); g_p = p; } // W it can run
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// A captured copy: of a member, one that a copy of the closure re-points.
void c1() { CD L; CTwo T{CKeeper(L), 0}; auto l = [T] { return T.m_k.m_p; }; g_p = l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void c1d() { CD L; CTwo T{CKeeper(L), 0}; CTwo U = T; g_p = U.m_k.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void c2() { CD L; CTwo T{CKeeper(L), 0}; auto l = [T] { return T.m_q; }; g_p = l(); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stor{{.*}}
void c3() { CD L; CD const *p = &L; auto l = [p]() mutable { g_p = p; p = &g_D; }; auto k = l; l(); k(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void c4(int _n) { int const *p = nullptr; auto l = [=] { static int s; p == &s ? (void)0 : (void)_n; }; l(); } // C
// Held by a function object that is only called.
void d1() { CD L; CHolder h = [&] { g_p = &L; }; h(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void d2() { CD L; CHolder h = [&] { (void)L; }; h(); } // C
void d3() { CD L; auto k = [](CHolder const &_h) { _h(); }; k([&] { g_p = &L; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// In a constructor's initializer and a default member initializer, as directly.
struct CI1 { int m_i; CI1() : m_i([&] { CD L; auto l = [&] { g_p = &L; }; l(); return 0; }()) {} }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct CI1d { int m_i; CI1d() : m_i([&] { CD L; g_p = &L; return 0; }()) {} }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct CI2 { int m_i = [&] { CD L; auto l = [&] { g_p = &L; }; l(); return 0; }(); CI2() {} }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct CI2d { int m_i = [&] { CD L; g_p = &L; return 0; }(); CI2d() {} }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
struct CI3 { int m_i; CI3() : m_i([&] { CD L; auto l = [&] { (void)L; }; l(); return 0; }()) {} }; // C
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M; CD const *mp_p = nullptr; CMap mp_L; DMibActorEntryCleared(mp_L) CE *mp_pE = nullptr;
	// A store into a member from a named closure in place.
	void e1(DMibKeepsArgument CD const *_p) { auto l = [&] { mp_p = _p; }; l(); } // C declared to be kept
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (sto{{.*}}
	void e2() { CD L; auto l = [&] { mp_p = &L; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	void e3() { CD L; auto l = [](CApp &_This, CD const *_p) { _This.mp_p = _p; }; l(*this, &L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	// The phase's own collection, by a parameter and by a result.
	void f1() { auto l = [](CMap &_M) { _M.f_Clear(); }; l(mp_M); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void f2() { auto l = [](CMap &_M) { _M.f_Clear(); }; l(mp_M); } // C
	DMibActorPhase(Destroy) void f3() { auto l = [&]() -> CMap & { return mp_M; }; l().f_Clear(); } // C
	void f4() { CMap M; auto l = [](CMap &_M) { _M.f_Clear(); }; l(M); } // C
	// Cleared before, with only the making of closures between; awaited, other code can have run between.
	void g1() { mp_pE = nullptr; auto l = [&](CMap &_M) { _M.f_Clear(); }; auto k = [&, l] { l(mp_L); }; k(); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_L' loses an entry here, but 'mp_pE', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on ev{{.*}}
	FI g2() { mp_pE = nullptr; co_await [&]() -> FI { mp_L.f_Clear(); co_return 0; }(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_L' loses an entry here, but 'mp_pE', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
	FI g2d() { mp_pE = nullptr; co_await fg_Wait(); mp_L.f_Clear(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_L' loses an entry here, but 'mp_pE', declared to be cleared with the entry it points to (DMibActorEntryCle{{.*}}
	FI g3() { CD L; co_await [&]() -> FI { g_p = &L; co_return 0; }(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
	FI g4() { CD L; co_await [&]() -> FI { CD const *p = &L; (void)p; co_return 0; }(); co_return 0; } // C
	// A parameter nothing binds has a value of its own at each run.
	void h1() { fg_InPlace([&] { auto l = [&](auto _n) { mp_L.f_FindEqual(_n); }; l(1); l('a'); }); } // C
};
// An expression without a type in a pattern's initializer: nothing to ask.
template <typename T> struct TNoType { T m_t; TNoType(int _i) : m_t(_i, [&] { return _i; }()) { auto l = [&] { return T(_i, _i); }; (void)l; } }; // C
// A parameter of a closure lowered here is a local that holds what the run gives it: a null pointer, a pointer to a whole object.
struct CBox { CD m_Plain; }; typedef char const *TV; inline constexpr char gc_X = 0; void fg_Need(DMibStaticStorage TV _p);
CD *i1(DMibReturnsPart() CBox *) { CD *p = [](CD *_p) static { return _p; }(nullptr); ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'i1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; {{.*}}
CD *i2(DMibReturnsPart() CBox *_r) { CD *p = [](auto *_p) static { return _p; }(&_r->m_Plain); return p + 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'i2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; {{.*}}
CD *i3(DMibReturnsPart() CBox *_r) { auto l = [](auto *_p) { return _p; }; CD *p = l(&_r->m_Plain); ++p; return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_r' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here;{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:113: warning: 'i3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; {{.*}}
CD *i4(DMibReturnsPart() CBox *_r) { auto l = [](auto *_p) { return _p; }; return l(&_r->m_Plain); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: '_r' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here;{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:83: warning: 'i4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it name{{.*}}
// In a lambda in a type, as in a function.
template <typename T> using TInType = decltype([] { fg_Need([](this auto const &, TV _p) { return _p; }(&gc_X)); return 0; });
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void j1() { (void)TInType<int>{}(); } // C
DMibStaticStorage extern TV g_pStatic;
template <typename T> using TInitCapture = decltype([] { auto l = [v = g_pStatic] { return v; }; fg_Need(l()); return 0; });
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void j2() { (void)TInitCapture<int>{}(); } // C
template <typename T> using TReferenceCapture = decltype([] { TV v = nullptr; auto l = [&] { return v; }; fg_Need(l()); return 0; });
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a{{.*}}
void j3() { (void)TReferenceCapture<int>{}(); } // C
template <typename T> using TLocalAddress = decltype([] { char L = 0; auto l = [&] { fg_Need(&L); }; l(); return 0; }); // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
void j4() { (void)TLocalAddress<int>{}(); }
