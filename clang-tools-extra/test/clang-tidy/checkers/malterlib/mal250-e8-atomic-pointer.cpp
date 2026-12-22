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
		T *fetch_add(long _n) noexcept;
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
	void e05(CA &_o) { fp_Take(_o.mp_pCur.exchange(nullptr)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_p' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
};
