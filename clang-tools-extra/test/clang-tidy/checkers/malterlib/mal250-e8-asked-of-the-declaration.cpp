// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// Four answers that were given by a form where the declaration or the object decides: a function that only has the name of a
// move can change what it is given; an array of the function's own storage, also one that a reference extends, is asked first
// whether anything else named it, the other operands of the same call too. Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
inline constexpr CD gc_A; inline constexpr CD gc_B; extern CD const *g_pO; bool fg_B(); int fg_N(); void fg_May();
using TV = CD const *; using AR = TV [2];
void fg_Need(DMibStaticStorage TV _p); void fg_Take(DMibStaticStorage TV const (&_a)[2]); void fg_Ch(TV *_p); void fg_ChA(AR &_a);
template <typename F> void fg_Run(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }

// A move by its declaration.
namespace NMine { TV &move(TV &_p) { _p = g_pO; return _p; } TV &fg_Move(TV &_p) { _p = g_pO; return _p; } TV &fg_Forward(TV &_p) { _p = g_pO; return _p; } }
struct CH { static TV &fg_Move(TV &_p) { _p = g_pO; return _p; } TV &fg_Forward(TV &_p) { _p = g_pO; return _p; } static TV &forward(TV &_p) { _p = g_pO; return _p; } };
void m01() { TV v = &gc_A; auto l = [&] { TV q = CH::fg_Move(v); (void)q; }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m02() { TV v = &gc_A; auto l = [&] { TV q = CH().fg_Forward(v); (void)q; }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m03() { TV v = &gc_A; auto l = [&] { TV q = NMine::move(v); (void)q; }; l(); fg_Need(v); } // W a free function, not a listed one
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m04() { TV v = &gc_A; auto l = [&] { TV q = CH::forward(v); (void)q; }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m05() { TV v = &gc_A; auto l = [&] { auto m = [&] { TV q = CH::fg_Move(v); (void)q; }; m(); }; l(); fg_Need(v); } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m06() { TV v = &gc_A; fg_Run([&] { TV q = CH::fg_Move(v); (void)q; }); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m09() { TV v = &gc_A; auto l = [&] { TV q = NMine::fg_Move(v); (void)q; }; l(); fg_Need(v); } // W the name in another namespace
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m10() { TV v = &gc_A; fg_Run([&] { TV q = NMine::fg_Move(v); (void)q; }); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m11() { TV v = &gc_A; auto l = [&] { (void)NMine::fg_Move(v); }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m12() { TV v = &gc_A; auto l = [&] { TV q = NMine::fg_Move(v); (void)q; fg_Need(v); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m13() { TV v = &gc_A; auto l = [&] { TV q = NMine::fg_Forward(v); (void)q; }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m14() { TV v = &gc_A; TV q = NMine::fg_Move(v); (void)q; fg_Need(v); } // W the direct form
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void m07() { TV v = &gc_A; auto l = [&] { TV q = v; (void)q; }; l(); fg_Need(v); } // C read
void m08() { TV v = &gc_A; auto l = [&] { TV q = fg_Move(v); (void)q; }; l(); fg_Need(v); } // C the listed one
namespace NP { template <typename T> struct TCPool { T *f_GetFirst(); }; }
struct CE { int m_Value = 0; }; extern CE *g_pE; struct CHE { static CE *&fg_Move(CE *&_p) { _p = g_pE; return _p; } };
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CE> mp_Pool; DMibActorEntriesOf(mp_Pool) CE *mp_pCur = nullptr;
	void e01() { CE *p = mp_Pool.f_GetFirst(); auto l = [&] { CE *q = CHE::fg_Move(p); (void)q; }; l(); mp_pCur = p; } // W an entry
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void e02() { CE *p = mp_Pool.f_GetFirst(); fg_Run([&] { CE *q = CHE::fg_Move(p); (void)q; }); mp_pCur = p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void e03() { CE *p = mp_Pool.f_GetFirst(); auto l = [&] { CE *q = p; (void)q; }; l(); mp_pCur = p; } // C
};

// An array that a reference extends.
void x01() { CD L; TV (&&r)[2] = {&gc_A, &gc_B}; TV *p = r; p[0] = &L; fg_Take(r); } // W an extended temporary, by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x02() { TV (&&r)[2] = {&gc_A, &gc_B}; fg_Ch(r); fg_Take(r); } // W given away
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x03() { TV (&&r)[2] = {&gc_A, &gc_B}; fg_ChA(r); fg_Take(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x04() { CD L; TV (&&r)[2] = {&gc_A, &gc_B}; r[0] = &L; fg_Take(r); } // W by its name
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x05() { CD L; TV (&&r)[2] = {&gc_A, &gc_B}; for (auto &e : r) e = &L; fg_Take(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x06() { CD L; TV (&&r)[2] = {&gc_A, &gc_B}; auto l = [&] { r[0] = &L; }; l(); fg_Take(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x07() { CD L; TV (&&r)[2] = {&gc_A, &gc_B}; auto &q = r[fg_N()]; q = &L; fg_Take(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x08() { CD L; AR const &r = AR{&gc_A, &gc_B}; const_cast<TV &>(r[0]) = &L; fg_Take(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x09() { CD L; TV (&&r)[2] = {&gc_A, &gc_B}; TV *p = &r[1]; *p = &L; fg_Take(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x10() { CD L; TV N[2] = {&gc_A, &gc_B}; TV *p = N; p[0] = &L; fg_Take(N); } // W the named array
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void y01() { TV (&&r)[2] = {&gc_A, &gc_B}; fg_Take(r); } // C
void y02() { fg_Take({&gc_A, &gc_B}); } // C
void y03() { for (int i = 0; i < 2; ++i) { TV (&&r)[2] = {&gc_A, &gc_B}; fg_Take(r); fg_May(); } } // C made anew in each round
void y04() { TV (&&r)[2] = {&gc_A, &gc_B}; fg_Take(r); fg_Take(r); } // C lent

// One array given twice in the same call.
void fg_TwoR(DMibStaticStorage TV const (&_a)[2], TV (&_b)[2]); void fg_TwoS(TV (&_b)[2], DMibStaticStorage TV const (&_a)[2]); void fg_TwoP(DMibStaticStorage TV const (&_a)[2], TV *_b); void fg_TwoE(DMibStaticStorage TV const (&_a)[2], TV &_b); void fg_TwoC(DMibStaticStorage TV const (&_a)[2], TV const (&_b)[2]); void fg_TwoD(DMibStaticStorage TV const (&_a)[2], DMibStaticStorage TV const (&_b)[2]);
struct CM { CM(DMibStaticStorage TV const (&_a)[2], TV (&_b)[2]); void f_Two(DMibStaticStorage TV const (&_a)[2], TV (&_b)[2]); static void fs_Two(TV (&_b)[2], DMibStaticStorage TV const (&_a)[2]); void operator () (DMibStaticStorage TV const (&_a)[2], TV (&_b)[2]); }; extern CM g_M;
template <typename F> void fg_Both(DMibStaticStorage TV const (&_a)[2], DMibRunsGivenFunctionInPlace F &&_f) { _f(); fg_Take(_a); }
void w01() { TV N[2] = {&gc_A, &gc_B}; fg_TwoR(N, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w02() { TV N[2] = {&gc_A, &gc_B}; fg_TwoS(N, N); } // W the other order
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w03() { TV N[2] = {&gc_A, &gc_B}; fg_TwoP(N, N); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w04() { TV N[2] = {&gc_A, &gc_B}; fg_TwoP(N, &N[1]); } // W to an element
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w05() { TV N[2] = {&gc_A, &gc_B}; fg_TwoE(N, N[1]); } // W an element by reference
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w06() { TV N[2] = {&gc_A, &gc_B}; CM C(N, N); } // W a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w07() { TV N[2] = {&gc_A, &gc_B}; g_M.f_Two(N, N); } // W a member function
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w08() { TV N[2] = {&gc_A, &gc_B}; CM::fs_Two(N, N); } // W a static one
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w09() { TV N[2] = {&gc_A, &gc_B}; g_M(N, N); } // W an operator
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w10() { TV (&&r)[2] = {&gc_A, &gc_B}; fg_TwoR(r, r); } // W one a reference extends
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w11() { TV N[2] = {&gc_A, &gc_B}; fg_Both(N, [&] { N[0] = g_pO; }); } // W a closure that names it
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w12() { TV N[2] = {&gc_A, &gc_B}; for (int i = 0; i < 2; ++i) fg_TwoR(N, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w13() { TV N[2] = {&gc_A, &gc_B}; TV (&r)[2] = N; fg_TwoR(N, r); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w14() { TV N[2] = {&gc_A, &gc_B}; TV *p = N; fg_TwoP(N, p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void c01() { TV N[2] = {&gc_A, &gc_B}, M[2] = {}; fg_TwoR(N, M); } // C two arrays
void c02() { TV N[2] = {&gc_A, &gc_B}; fg_TwoC(N, N); } // C the other to const
void c03() { TV N[2] = {&gc_A, &gc_B}; fg_TwoD(N, N); } // C both declared
