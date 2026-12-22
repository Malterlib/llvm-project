// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DEFINITION-2 3.1, 3.3: a lambda called where it is written is a part of the body, one with an explicit object
// parameter too: its body is judged where it is called. One whose body names that parameter can call the closure again
// through it: it stays a body of its own, its parameters unproven. Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
typedef char const *TV;
inline constexpr char gc_C = 'x';
bool fg_B();
void fg_Need(DMibStaticStorage TV _p);
void c01() { fg_Need([](this auto const &, TV a) { return a; }(&gc_C)); } // C
void c02() { fg_Need([](this auto, TV a) { return a; }(&gc_C)); } // C
void c03() { fg_Need([](this auto &&, TV a) { return a; }(&gc_C)); } // C
void c04() { fg_Need([](this auto &&_Self, TV a) { return a; }(&gc_C)); } // C
void c05() { TV v = &gc_C; fg_Need([v](this auto const &) { return v; }()); } // C
void c06() { TV v = &gc_C; fg_Need([v](this auto) { return v; }()); } // C
void c07() { TV v = &gc_C; fg_Need([&](this auto const &) { return v; }()); } // C
void c08() { fg_Need([](this auto const &, TV a) { return a; }.operator()(&gc_C)); } // C
void c09() { [](this auto const &, auto a) { fg_Need(a); }(&gc_C); } // C
void c10() { TV v = nullptr; [&](this auto const &) { v = &gc_C; }(); fg_Need(v); } // C
void w01(TV _p) { fg_Need([](this auto const &, TV a) { return a; }(_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w02(TV _p) { fg_Need([](this auto, TV a) { return a; }(_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w03(TV _p) { TV v = _p; fg_Need([v](this auto const &) { return v; }()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w04(TV _p) { TV v = _p; fg_Need([v](this auto) { return v; }()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w05(TV _p) { TV v = _p; fg_Need([&](this auto const &) { return v; }()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w06(TV _p) { fg_Need([](this auto const &, TV a) { return a; }.operator()(_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w07(TV _p) { TV v = &gc_C; [&](this auto const &) { v = _p; }(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w08(TV _p) { [](this auto const &, auto a) { fg_Need(a); }(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w09(TV _p) { [](this auto const &_Self, int n, TV a) -> void { if (n) _Self(n - 1, a); else fg_Need(a); }(3, _p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}

struct CE { int m_Value = 0; };
template <typename T> struct TCPool { T *f_GetFirst(); };
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CE> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CE *mp_pCur = nullptr;
	void fp_Take(DMibActorEntriesOf(mp_Pool) CE *_p);
	void c20() { fp_Take([](this auto const &, CE *a) { return a; }(mp_Pool.f_GetFirst())); } // C
	void c21() { [&](this auto const &) { mp_pCur = mp_Pool.f_GetFirst(); }(); } // C
	void w20(CE *_p) { fp_Take([](this auto const &, CE *a) { return a; }(_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w21(CA &_o) { [&](this auto const &) { mp_pCur = _o.mp_Pool.f_GetFirst(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
};
