// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference,malterlib-coroutine-reference-parameter,malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -nostdinc++ -I %S/Inputs

// The same by the rules of parameters, coroutines and phases.
// W: wrong, C: clean; "reported" beside C: a false report that is known. (silent: a stated row)
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; thread_local int t_V; int g_V; int *g_p; void fg_May(); bool fg_B(); TCFuture<int> fg_W(); TCFuture<int> fg_R(int const &_r); struct CO { int m_n; int const &f_G() const; };
struct CA : CActor { int m_n; int *m_p; CO m_O; TCFuture<int> f_1(int _a) { int const *p = &m_n; int L = 0; auto c = [&] { p = &L; fg_May(); p = &g_V; }; try { c(); } catch (...) { } co_await fg_W(); co_return *p; } // ? this or a local
	TCFuture<int> f_2(int const &_r) { int const *p = &g_V; auto c = [&] { p = &_r; fg_May(); p = &g_V; }; try { c(); } catch (...) { } co_await fg_W(); co_return *p; } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: TCFuture coroutine 'f_2' is a member function of actor 'CA' and takes {{.*}}
	TCFuture<int> f_3(int const &_r) { int const *p = &_r; auto c = [&] { try { fg_May(); p = &g_V; } catch (...) { } }; c(); co_await fg_W(); co_return *p; } // W not stored
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: TCFuture coroutine 'f_3' is a member function of actor 'CA' and takes {{.*}}
	TCFuture<int> f_4(int const &_r) { int const *p = &_r; auto c = [&] { p = &g_V; }; c(); co_await fg_W(); co_return *p; } // C stored (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: TCFuture coroutine 'f_4' is a member function of actor 'CA' and takes {{.*}}
	TCFuture<int> f_5() { CA *pT = nullptr; auto c = [&] { pT = this; fg_May(); pT = nullptr; }; try { c(); } catch (...) { } co_await fg_W(); if (pT) pT->m_n = 1; co_return 0; } // ? this
	TCFuture<int> f_6(int const &_r) { int const *p = &_r; try { fg_May(); p = &g_V; } catch (...) { } co_await fg_W(); co_return *p; } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: TCFuture coroutine 'f_6' is a member function of actor 'CA' and takes {{.*}}
	int *f_7() { int L = 0; int *p = &m_n; auto c = [&] { p = &L; fg_May(); p = &m_n; }; try { c(); } catch (...) { } return p; } // ? a local's address
	int *f_8() { int L = 0; int *p = &m_n; try { p = &L; fg_May(); p = &m_n; } catch (...) { } return p; } // ? direct
};
struct CPh : CPhaseActor { DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> mp_M; NMib::NContainer::TCMap<int, int> mp_N; void a1() { auto *p = &mp_N; auto c = [&] { p = &mp_M; fg_May(); p = &mp_N; }; try { c(); } catch (...) { } p->f_Clear(); } // W a phase collection
// CHECK-MESSAGES: :[[@LINE-1]]:242: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or mo{{.*}}
	void a2() { auto *p = &mp_N; try { p = &mp_M; fg_May(); p = &mp_N; } catch (...) { } p->f_Clear(); } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or mo{{.*}}
	void a3() { auto *p = &mp_M; auto c = [&] { try { fg_May(); p = &mp_N; } catch (...) { } }; c(); p->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or mo{{.*}}
	void a4() { auto *p = &mp_N; auto c = [&] { p = &mp_M; p = &mp_N; }; c(); p->f_Clear(); } // C (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or mo{{.*}}
	void a5() { auto *p = &mp_N; auto c = [&] { p = &mp_M; fg_May(); p = &mp_N; }; c(); p->f_Clear(); } // C returned (reported)
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or mo{{.*}}
};
unsigned fg_Z(unsigned _n) { unsigned v = 1; auto c = [&] { v = 0; fg_May(); v = 1; }; try { c(); } catch (...) { } return __builtin_ctz(v); } // W zero (silent: a stated row)
unsigned fg_Z2(unsigned _n) { unsigned v = 1; auto c = [&] { v = 0; fg_May(); v = 1; }; c(); return __builtin_ctz(v); } // C
unsigned fg_Z3() { unsigned v = 0; auto c = [&] { try { fg_May(); v = 1; } catch (...) { } }; c(); return __builtin_ctz(v); } // W (silent: a stated row)
unsigned fg_Z4() { unsigned v = 0; try { fg_May(); v = 1; } catch (...) { } return __builtin_ctz(v); } // W direct (silent: a stated row)
