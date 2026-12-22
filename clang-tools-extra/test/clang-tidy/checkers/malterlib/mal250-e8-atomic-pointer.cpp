// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs -Wno-atomic-implicit-seq-cst

// DEFINITION-2 2.3.5: an atomic pointer (`std::atomic<T *>`, `T *_Atomic`) is a pointer slot, and may be declared as one:
// `store` and the builtin stores are stores, `load` a load, an exchange a store whose result is a load of what it held; a
// comparing exchange leaves in each place what it held or what it is given. Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
namespace std
{
	template <typename T> struct atomic;
	template <typename T> struct atomic<T *>
	{
		atomic() noexcept;
		constexpr atomic(T *_p) noexcept;
		atomic(atomic const &) = delete;
		void store(T *_p, int _Order = 5) noexcept;
		T *load(int _Order = 5) const noexcept;
		T *exchange(T *_p, int _Order = 5) noexcept;
		bool compare_exchange_strong(T *&_pExpected, T *_pDesired) noexcept;
		bool compare_exchange_weak(T *&_pExpected, T *_pDesired) noexcept;
		T *fetch_add(long _n) noexcept;
		T *operator ++ () noexcept;
		T *operator ++ (int) noexcept;
		T *operator += (long _n) noexcept;
		T *operator = (T *_p) noexcept;
		operator T *() const noexcept;
	};
	template <> struct atomic<int> { atomic(int _i) noexcept; void store(int _i) noexcept; };
}
struct CD { int m_V = 0; };
inline constexpr CD gc_D;
CD const *g_pRaw = nullptr;
std::atomic<CD const *> g_Plain;
void fg_Need(DMibStaticStorage CD const *_p);
void fg_Atomic(std::atomic<CD const *> &_r);
bool fg_Next();
struct CSlots
{
	DMibStaticStorage std::atomic<CD const *> m_a = nullptr; // C
	DMibStaticStorage CD const *_Atomic m_b = nullptr; // C
	DMibStaticStorage CD const *m_c = nullptr;
	DMibStaticStorage CD const *_Atomic m_d; // W no value
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_d' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	DMibStaticStorage std::atomic<int> m_i = 0; // W a misuse
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_i' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void c01() { m_a.store(&gc_D); m_a.store(nullptr); m_a = &gc_D; m_a.store(m_b); } // C
	void c02() { m_b = &gc_D; } // C
	void c03() { fg_Need(m_a.load()); fg_Need(m_a); fg_Need(m_b); } // C
	void c04() { fg_Need(m_a.exchange(&gc_D)); } // C
	void c05() { __atomic_store_n(&m_c, &gc_D, __ATOMIC_RELEASE); fg_Need(__atomic_load_n(&m_c, __ATOMIC_ACQUIRE)); } // C
	void c06() { fg_Need(__atomic_exchange_n(&m_c, nullptr, __ATOMIC_ACQ_REL)); } // C
	void c07() { CD const *p = nullptr; m_a.compare_exchange_strong(p, &gc_D); fg_Need(p); } // C
	void c08() { CD const *p = &gc_D; __atomic_store(&m_c, &p, __ATOMIC_RELEASE); } // C
	void w01() { m_a.store(g_pRaw); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w02() { m_b = g_pRaw; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_b' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w03() { (void)m_a.exchange(g_pRaw); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w04() { m_a = g_pRaw; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w05() { __atomic_store_n(&m_c, g_pRaw, __ATOMIC_RELEASE); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_c' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w06() { (void)__atomic_exchange_n(&m_c, g_pRaw, __ATOMIC_ACQ_REL); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_c' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w07() { CD const *p = nullptr; m_a.compare_exchange_strong(p, g_pRaw); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w08() { CD const *p = g_pRaw; m_a.compare_exchange_strong(p, &gc_D); fg_Need(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
	void w09() { CD const *p = g_pRaw; __atomic_store(&m_c, &p, __ATOMIC_RELEASE); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_c' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w10() { fg_Atomic(m_a); } // W the view given away
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
	void w11() { CD const *p = nullptr; __atomic_compare_exchange_n(&m_c, &p, g_pRaw, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_c' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
};
struct CMade { DMibStaticStorage std::atomic<CD const *> m_a; CMade() : m_a(&gc_D) {} CMade(CD const *_p) : m_a(_p) {} }; // W the second constructor
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'm_a' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void p01() { g_Plain.store(&gc_D); (void)g_Plain.load(); } // C
void p02() { fg_Need(g_Plain.load()); } // W an undeclared slot proves nothing
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void p03() { std::atomic<CD const *> a(&gc_D); fg_Need(a.load()); } // C a local slot
void p04() { std::atomic<CD const *> a(&gc_D); a.store(g_pRaw); fg_Need(a.load()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void p05() { std::atomic<CD const *> a(&gc_D); fg_Atomic(a); fg_Need(a.load()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void p06() { CD L; std::atomic<CD const *> a; fg_Need(a.exchange(&L)); } // C what it held: null, as it is made
void p07() { CD L; std::atomic<CD const *> a; a.exchange(&L); fg_Need(a.exchange(nullptr)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void p08() { std::atomic<CD const *> a(&gc_D); auto l = [&] DMibStaticStorage () -> CD const * { return a.load(); }; l(); } // W a price: a member function called in a closure isn't told as a read
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'operator()' is declared to give what has static storage duration (DMibStaticStorage){{.*}}
// A comparing exchange: the expected value holds what it held or what the slot did, the slot what it held or what it is
// given, also where one of the two is null.
void q01(CD const *_p) { std::atomic<CD const *> a(_p); CD const *e = nullptr; a.compare_exchange_strong(e, &gc_D); fg_Need(e); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q02(CD const *_p) { std::atomic<CD const *> a(_p); CD const *e = &gc_D; a.compare_exchange_strong(e, &gc_D); fg_Need(e); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q03() { CD const *e = nullptr; while (!g_Plain.compare_exchange_weak(e, &gc_D)) {} fg_Need(e); } // W the usual loop
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q04(CD const *_p) { std::atomic<CD const *> a; CD const *e = nullptr; a.compare_exchange_strong(e, _p); fg_Need(a.load()); } // W the slot
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q05(CD const *_p) { std::atomic<CD const *> a(&gc_D); CD const *e = nullptr; a.compare_exchange_strong(e, _p); fg_Need(a.exchange(nullptr)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q06(CD const *_p) { CD const *v = _p; CD const *e = nullptr; __atomic_compare_exchange_n(&v, &e, &gc_D, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); fg_Need(e); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:162: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q07(CD const *_p) { CD const *v = _p; CD const *e = nullptr; CD const *d = &gc_D; __atomic_compare_exchange(&v, &e, &d, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); fg_Need(e); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q08(CD const *_p) { CD const *_Atomic v = _p; CD const *e = nullptr; __c11_atomic_compare_exchange_strong(&v, &e, &gc_D, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); fg_Need(e); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:172: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q09(CD const *_p) { std::atomic<CD const *> a(_p); CD const *e = nullptr; if (!a.compare_exchange_strong(e, &gc_D)) fg_Need(e); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void q10() { std::atomic<CD const *> a(nullptr); CD const *e = nullptr; a.compare_exchange_strong(e, &gc_D); fg_Need(a.load()); fg_Need(e); } // C
void q11() { std::atomic<CD const *> a(&gc_D); CD const *e = nullptr; while (!a.compare_exchange_weak(e, nullptr)) {} fg_Need(e); fg_Need(a.load()); } // C
// A step, the same of the three slots: of static data proven (6.1.2), of an entry not (6.2.3).
struct CSteps
{
	DMibStaticStorage std::atomic<CD const *> m_a = nullptr;
	DMibStaticStorage CD const *_Atomic m_b = nullptr;
	DMibStaticStorage CD const *m_c = nullptr;
	void s01() { ++m_a; ++m_b; ++m_c; } // C
	void s02() { m_a += 1; m_c += 1; } // C
	void s03() { fg_Need(m_a.fetch_add(1)); fg_Need(__atomic_fetch_add(&m_c, 1, __ATOMIC_RELAXED)); fg_Need(m_a++); } // C
};
// The result of an exchange is what the slot held, never what is put in (R111 (b)); null proves a pointer, not a
// reference made from it (6.1.1, R111 (a)).
void fg_NeedRef(DMibStaticStorage CD const &_r);
DMibStaticStorage CD const &fg_Give(CD const *_p) { std::atomic<CD const *> a; return *a.exchange(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'fg_Give' is declared to give what has static storage duration (DMibStaticStorage), b{{.*}}
struct CRef { DMibStaticStorage CD const &m_r; };
void h01(CD const *_p) { std::atomic<CD const *> a(&gc_D); fg_Need(a.exchange(_p)); } // C
void h02(CD const *_p) { std::atomic<CD const *> a(_p); fg_Need(a.exchange(&gc_D)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void h03(CD const *_p) { std::atomic<CD const *> a(&gc_D); a.exchange(_p); fg_Need(a.exchange(&gc_D)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void h04() { CD L; std::atomic<CD const *> a; fg_NeedRef(*a.exchange(&L)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_r' is declared to refer to what has static storage duration (DMibStaticStorage), bu{{.*}}
void h05() { CD L; std::atomic<CD const *> a; DMibStaticStorage CD const &r = *a.exchange(&L); (void)r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'r' is declared to refer to what has static storage duration (DMibStaticStorage), but{{.*}}
void h06() { CD L; std::atomic<CD const *> a; CRef R{*a.exchange(&L)}; (void)R; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_r' is declared to refer to what has static storage duration (DMibStaticStorage), b{{.*}}
void h07(CD const *_p) { std::atomic<CD const *> a(&gc_D); fg_NeedRef(*a.exchange(_p)); } // C
void h08(CD const *_p) { CD const *p = &gc_D; CD const *q = p; p = _p; fg_Need(q); } // C
void h09(CD const *_p) { for (CD const *p = &gc_D; fg_Next(); p = _p) fg_Need(p); } // W the second round
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
struct CE { int m_Value = 0; };
namespace NP { template <typename T> struct TCPool { T *f_GetFirst(); }; }
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CE> mp_Pool;
	DMibActorEntriesOf(mp_Pool) std::atomic<CE *> mp_pCur = nullptr; // C
	void fp_Take(DMibActorEntriesOf(mp_Pool) CE *_p);
	void e01() { mp_pCur.store(mp_Pool.f_GetFirst()); fp_Take(mp_pCur.load()); } // C
	void e02() { fp_Take(mp_pCur.exchange(nullptr)); } // C
	void e03(CE *_p) { mp_pCur.store(_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_pCur' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void e04(CA &_o) { mp_pCur.store(_o.mp_pCur.load()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_pCur' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	DMibActorEntriesOf(mp_Pool) CE *_Atomic mp_pAtomic = nullptr;
	DMibActorEntriesOf(mp_Pool) CE *mp_pPlain = nullptr;
	void s04() { ++mp_pCur; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void s05() { ++mp_pAtomic; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_pAtomic' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what {{.*}}
	void s06() { ++mp_pPlain; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_pPlain' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but w{{.*}}
	void s07() { mp_pCur.fetch_add(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void e06() { CE *e = nullptr; mp_pCur.compare_exchange_strong(e, mp_Pool.f_GetFirst()); fp_Take(e); } // C
	void e07(CE *_p) { CE *e = nullptr; mp_pCur.compare_exchange_strong(e, _p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_pCur' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void e08() { std::atomic<CE *> a(&ms_Foreign); fp_Take(a.exchange(mp_pPlain)); } // W a foreign pointer comes out
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void e09() { std::atomic<CE *> a(mp_pPlain); fp_Take(a.exchange(&ms_Foreign)); } // C an entry comes out
	void e10() { std::atomic<CE *> a; fp_Take(a.exchange(&ms_Foreign)); } // C null
	void e11() { std::atomic<CE *> a; fp_TakeRef(*a.exchange(mp_pPlain)); } // W a reference made from null
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_r' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void e12() { std::atomic<CE *> a(mp_pPlain); fp_TakeRef(*a.exchange(nullptr)); } // C
	void fp_TakeRef(DMibActorEntriesOf(mp_Pool) CE &_r);
	static CE ms_Foreign;
	void e05(CA &_o) { fp_Take(_o.mp_pCur.exchange(nullptr)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
};
