// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// DEFINITION-2 2.1.5, 3.2, 6: a proven local read by reference in a closure in place (kept in a local that is only
// called, given to what runs it in place, called where it is written with a declared result, a coroutine awaited where it
// is made) is a read of that local, as a by-copy capture is one of the value it was made with. Every store of the local
// counts, and a closure that changes it keeps it unproven. Marks: // W wrong, // C correct.
#include "malterlib-concurrency.h"
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
typedef char const *TV;
inline constexpr char gc_C = 'x';
bool fg_B(); void fg_Swp(TV &, TV &);
void fg_Need(DMibStaticStorage TV _p);
template <typename F> auto fg_CallF(F _f) { return _f(); }
TCFuture<int> fg_Wait();
void c01() { TV v = &gc_C; auto l = [&] { }; fg_Need(v); l(); } // C
void c02() { TV v = &gc_C; auto l = [&] { fg_Need(v); }; fg_Need(v); l(); } // C
void c03() { TV v = nullptr; if (fg_B()) v = &gc_C; auto l = [&] { fg_Need(v); }; l(); } // C
void c04() { TV v = &gc_C; auto l = [&] { fg_Need(v); }; l(); v = nullptr; l(); } // C
void c05() { TV v = &gc_C; auto l = [&] { auto m = [&] { fg_Need(v); }; m(); }; l(); } // C
void c06() { TV v = &gc_C; auto l = [&] { [&] { fg_Need(v); }(); }; l(); } // C
void c07() { TV v = &gc_C; [&] { auto m = [&] { fg_Need(v); }; m(); }(); } // C
void c08() { TV v = &gc_C; auto l = [&](auto a) { fg_Need(v); }; l(1); l('c'); } // C
void c11() { TV v = &gc_C; auto l = [&]() mutable { fg_Need(v); }; l(); } // C
void c13() { TV v = &gc_C; auto l = [&] { TV u = v; fg_Need(u); fg_Need(fg_B() ? v : nullptr); }; l(); } // C
void c14() { TV v = &gc_C; auto l = [v] { auto m = [&] { fg_Need(v); }; m(); }; l(); } // C
void c15() { TV v = &gc_C; auto l = [&] { auto m = [v] { fg_Need(v); }; m(); }; l(); } // C
void w01(TV _p) { TV v = &gc_C; auto l = [&] { fg_Need(v); }; v = _p; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w02(TV _p) { TV v = &gc_C; auto l = [&] { fg_Need(v); v = _p; }; l(); l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w03(TV _p) { TV v = &gc_C; auto s = [&] { v = _p; }; auto l = [&] { fg_Need(v); }; s(); l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w04(TV _p) { TV v = &gc_C; TV *q = &v; auto l = [&] { fg_Need(v); }; *q = _p; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w05() { TV v; auto l = [&] { fg_Need(v); }; l(); v = &gc_C; } // W: no value
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w06(TV _p) { TV v = &gc_C; auto l = [&](auto a) { if constexpr (sizeof(a) == 1) v = _p; else fg_Need(v); }; l('c'); l(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w07(TV _p) { TV v = &gc_C; auto l = [&] { auto m = [&] { v = _p; }; m(); fg_Need(v); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w08(TV _p) { TV v = &gc_C; auto l = [&] { TV &r = v; r = _p; fg_Need(v); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w09(TV _p) { auto l = [&] { fg_Need(_p); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w10(TV _p) { TV v = _p; [&] { auto m = [&] { fg_Need(v); }; m(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w11(TV _p) { TV v = &gc_C; for (int i = 0; i < 2; ++i) { auto l = [&] { fg_Need(v); }; l(); v = _p; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w12(TV _p) { TV v = &gc_C; auto l = [&] { fg_Need(v); }; auto s = [&] { fg_Swp(v, _p); }; s(); l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> a01() { TV v = &gc_C; co_await [&]() -> TCFuture<int> { co_await fg_Wait(); fg_Need(v); co_return 0; }(); co_return 0; } // C
TCFuture<int> a02(TV _p) { TV v = &gc_C; auto f = [&]() -> TCFuture<int> { co_await fg_Wait(); fg_Need(v); co_return 0; }; auto g = f(); v = _p; co_await fg_Move(g); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> a03(TV _p) { TV v = _p; co_await [&]() -> TCFuture<int> { fg_Need(v); co_return 0; }(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void s09(TV _p) { TV v = &gc_C; auto l = [&] { auto m = [&](auto a) { v = _p; }; m(1); fg_Need(v); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void d07() { TV v = &gc_C; auto l = [&] { fg_Need(fg_Move(v)); }; l(); } // C
void d08(TV _p) { TV v = _p; auto l = [&] { fg_Need(fg_Move(v)); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void d09() { struct CL { int m_i = [&] { TV c = &gc_C; auto l = [c] { fg_Need(c); }; l(); return 0; }(); }; CL d; (void)d; } // C: made in the constructor
struct CMember { int m_i = [&] { TV c = &gc_C; auto l = [&] { fg_Need(c); }; l(); return 0; }(); }; // C (reported as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it her{{.*}}
void d10() { CMember d; (void)d; }
struct CMemberWrong { char m_c = 0; int m_i = [this] { TV c = &m_c; auto l = [c] { fg_Need(c); }; l(); return 0; }(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void d11() { CMemberWrong d; (void)d; }
void d01() { TV v = &gc_C; (void)[&] DMibStaticStorage () -> TV { return v; }(); } // C
void d02() { TV v = &gc_C; (void)[&] DMibStaticStorage () -> TV { return fg_B() ? v : nullptr; }(); } // C
void d03(TV _p) { TV v = _p; (void)[&] DMibStaticStorage () -> TV { return v; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'operator()' is declared to give what has static storage duration (DMibStaticStorage){{.*}}
void d04(TV _p) { TV v = &gc_C; (void)[&] DMibStaticStorage () -> TV { v = _p; return v; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'operator()' is declared to give what has static storage duration (DMibStaticStorage){{.*}}
void d05(TV _p) { TV v = &gc_C; for (int i = 0; i < 2; ++i) { (void)[&] DMibStaticStorage () -> TV { return v; }(); v = _p; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'operator()' is declared to give what has static storage duration (DMibStaticStorage){{.*}}
// What isn't a load can change it out of sight.
void fg_EvilP(TV _p, TV const &_r) { const_cast<TV &>(_r) = _p; }
void fg_Unseen(TV const &_r);
TV const &fg_Same(TV const &_r);
void x01(TV _p) { TV v = &gc_C; auto l = [&] { fg_EvilP(_p, v); }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x02(TV _p) { TV v = &gc_C; auto l = [&] { const_cast<TV &>(fg_Same(v)) = _p; }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:99: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x03(TV _p) { TV v = &gc_C; auto l = [&] { TV const &r = v; const_cast<TV &>(r) = _p; }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x04(TV _p) { TV v = &gc_C; auto l = [&] { *const_cast<TV *>(&v) = _p; }; l(); fg_Need(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void x05() { TV v = &gc_C; auto l = [&] { fg_Unseen(v); }; l(); fg_Need(v); } // W (a price: lent in a closure isn't told from given)
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void i01() { TV v = &gc_C; fg_CallF([&] { fg_Need(v); return 0; }); } // W: it leaves
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
struct CE { int m_Value = 0; };
namespace NP
{
template <typename T> struct TCPool
{
	struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
	T *f_GetFirst(); CIterator begin(); CIterator end();
};
}
template <typename F> void fg_CallE(F _f);
template <typename F> void fg_Runs(DMibRunsGivenFunctionInPlace F const &_f) { _f(); }
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CE> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CE *mp_pCur = nullptr;
	void fp_Take(DMibActorEntriesOf(mp_Pool) CE *_p);
	void c01() { CE *p = mp_Pool.f_GetFirst(); auto l = [&] { fp_Take(p); }; l(); fp_Take(p); } // C
	void c02() { CE *p = nullptr; if (fg_B()) p = mp_Pool.f_GetFirst(); auto l = [&] { mp_pCur = p; }; l(); } // C
	void c03() { CE *p = mp_Pool.f_GetFirst(); auto l = [&] { auto m = [&] { fp_Take(p); }; m(); }; l(); } // C
	void c04() { CE *p = mp_Pool.f_GetFirst(); auto l = [this, p] { auto m = [&] { fp_Take(p); }; m(); }; l(); } // C
	void c05() { CE *p = nullptr; auto l = [&] { fp_Take(p); }; l(); } // C
	void c06() { CE *p = mp_Pool.f_GetFirst(); fg_Runs([&] { fp_Take(p); }); } // C
	void c07(CA &_o) { CE *p = nullptr; auto l = [&] { _o.mp_pCur = p; }; l(); } // C
	void c08() { auto l = [&] { *&mp_pCur = mp_Pool.f_GetFirst(); }; l(); } // C
	void c10() { CE *p = nullptr; if (fg_B()) p = &*mp_Pool.begin(); auto l = [&] { fp_Take(p); }; l(); } // C
	void c11() { auto l = [&] { CE *p = nullptr; if (fg_B()) p = &*mp_Pool.begin(); fp_Take(p); }; l(); } // C
	// A null captured by copy proves nothing of what a cast that takes its const away writes into it.
	void c20() { CE *q = nullptr; auto l = [q, this] { fp_Take(q); }; l(); } // C
	void w20(CE *_p) { CE *q = nullptr; auto l = [q, this, _p] { const_cast<CE *&>(q) = _p; fp_Take(q); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w21(CE *_p) { CE *q = mp_Pool.f_GetFirst(); auto l = [q, this, _p] { const_cast<CE *&>(q) = _p; fp_Take(q); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	// A store through a view formed in the expression: of the slot it can be, each arm by itself (DEFINITION-2 6.1.8).
	DMibActorEntriesOf(mp_Pool) CE *mp_pOther = nullptr;
	void c12() { *(fg_B() ? &mp_pCur : &mp_pOther) = mp_Pool.f_GetFirst(); } // C
	void c13() { *const_cast<CE **>(&mp_pCur) = mp_Pool.f_GetFirst(); } // C
	void w15(CA &_o) { *(fg_B() ? &mp_pCur : &_o.mp_pCur) = mp_Pool.f_GetFirst(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void w16(CE *_p) { *(fg_B() ? &mp_pCur : &mp_pOther) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'mp_pOther' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
	void w17(CA &_o) { *const_cast<CE **>(&_o.mp_pCur) = mp_Pool.f_GetFirst(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void w01(CE *_p) { CE *p = mp_Pool.f_GetFirst(); auto l = [&] { fp_Take(p); }; p = _p; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w02(CE *_p) { CE *p = mp_Pool.f_GetFirst(); auto l = [&] { fp_Take(p); p = _p; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w03(CE *_p) { CE *p = _p; auto l = [&] { fp_Take(p); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w04(CA &_o) { CE *p = _o.mp_Pool.f_GetFirst(); auto l = [&] { fp_Take(p); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w05(CA &_o) { CE *p = mp_Pool.f_GetFirst(); auto l = [&] { _o.fp_Take(p); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w06() { CE *p = mp_Pool.f_GetFirst(); fg_CallE([&] { fp_Take(p); }); } // W: leaves
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w07(CA &_o) { auto l = [&] { *&_o.mp_pCur = mp_Pool.f_GetFirst(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void w08(CE *_p) { auto l = [&] { *&mp_pCur = _p; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void w10(CA &_o) { CE *p = mp_Pool.f_GetFirst(); auto l = [p, &_o] { _o.mp_pCur = p; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	void w11(CA &_o) { for (int i = 0; i < 2; ++i) { CE *p = i ? _o.mp_Pool.f_GetFirst() : nullptr; auto l = [p, this] { fp_Take(p); }; l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w12(CE *_p) { CE *p = nullptr; if (fg_B()) p = &*mp_Pool.begin(); else p = _p; fp_Take(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w13(CA &_o) { CE *p = nullptr; if (fg_B()) p = &*_o.mp_Pool.begin(); fp_Take(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void w14(CE *_p) { CE *p = mp_Pool.f_GetFirst(); auto l = [&] { auto m = [&] { p = _p; }; m(); fp_Take(p); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
};
