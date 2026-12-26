// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A member that holds what is kept erased: by a base pointer (L03), in bytes (L06), by an interface (L02), a void pointer (L07), the
// framework's function (L05). The parameters name no member (DMibKeepsArgumentIn), so each member whose type can hold anything counts
// (R373 (a)): the same with the bodies in sight (S) and only declared (D).
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#else
#define B(...) ;
#endif
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define KA DMibKeepsArgument
struct D11 { DMibSetInConstructor TCMap<int, int> m_M; D11(); D11(D11 &&) = default; };
void f11(D11 &a) { D11 b(static_cast<D11 &&>(a)); } // ? the source of a move defaulted in the class
struct D12 { DMibSetInConstructor TCMap<int, int> m_M; D12(); D12(D12 &&_o); };
void f12(D12 &a) { D12 b(static_cast<D12 &&>(a)); } // ? written
#ifdef SEEN
D12::D12(D12 &&_o) : m_M(static_cast<TCMap<int, int> &&>(_o.m_M)) {} // D1 = default ? written, its own body
// CHECK-MESSAGES-S: :[[@LINE-1]]:22: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'D12', or given where it can be; cha{{.*}}
#endif
struct D13 { DMibSetInConstructor TCMap<int, int> m_M; D13(); D13(D13 &&_o); };
#ifdef SEEN
D13::D13(D13 &&_o) = default; // D1 = default nobody calls it
// CHECK-MESSAGES-S: :[[@LINE-1]]:6: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'D13', or given where it can be; cha{{.*}}
#endif
struct D14 { DMibSetInConstructor TCMap<int, int> m_M; D14(); D14(D14 const &_o); };
#ifdef SEEN
D14::D14(D14 const &_o) = default; // D1 = default a copy constructor
#endif
struct CFo { CFo(); template <typename F> CFo(KA F const &_f); CFo(CFo const &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; }; struct CV { CFo m_f; int m_n = 0; };
struct CVis { virtual void f_On() = 0; CV *f_Get(); }; struct CVisI : CVis { CV *m_p; CVisI(CV &_v) : m_p(&_v) {} void f_On() override; }; inline CVis *g_pVis; extern CV *g_pV;
struct L01 { CVis *m_p; void s(KA CVisI &_v) B({ m_p = &_v; })
	void o() { g_pVis = m_p; } }; // W its base
// CHECK-MESSAGES-S: :[[@LINE-1]]:22: warning: 'm_p' can refer to what 'L01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:22: warning: 'm_p' can refer to what 'L01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct L02 { CVis *m_p; void s(KA CV &_v) B({ m_p = new CVisI(_v); })
	void o() { g_pVis = m_p; } }; // W put in an object made here, by its interface
// CHECK-MESSAGES-S: :[[@LINE-1]]:22: warning: 'm_p' can refer to what 'L02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:22: warning: 'm_p' can refer to what 'L02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct CHb { virtual ~CHb(); }; template <typename F> struct CHi : CHb { F m_f; CHi(F const &_f) : m_f(_f) {} }; template <typename R> struct TCF3; template <typename R, typename... P> struct TCF3<R (P...)> { CHb *m_p; TCF3(); template <typename F> TCF3(KA F const &_f) B(: m_p(new CHi<F>(_f)) {}) TCF3(TCF3 const &); TCF3 &operator = (TCF3 const &); R operator () (P...) const; }; inline TCF3<void ()> g_f3;
struct L03 { TCF3<void ()> m_f; template <typename F> void s(KA F const &_f) B({ m_f = _f; })
	void o() { g_f3 = m_f; } }; inline void L03_u() { int L = 0; L03 k; k.s([&] { ++L; }); k.o(); } // W a function object that owns by a base pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'L03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_f' can refer to what 'L03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct L04 { TCF3<void ()> m_f; void s(KA TCF3<void ()> const &_f) B({ m_f = _f; })
	void o() { g_f3 = m_f; } }; // W the same type given
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'L04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_f' can refer to what 'L04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct L05 { NMib::NFunction::TCFunction<void ()> m_f; template <typename F> void s(KA F const &_f) B({ m_f = _f; })
	void o(); }; inline NMib::NFunction::TCFunction<void ()> g_f5; void L05::o() { g_f5 = m_f; } // W the framework's function
// CHECK-MESSAGES-S: :[[@LINE-1]]:88: warning: 'm_f' can refer to what 'L05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:88: warning: 'm_f' can refer to what 'L05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
inline void L05_u() { int L = 0; L05 k; k.s([&] { ++L; }); k.o(); }
struct CBf { char m_a[64]; template <typename T> void f_Put(T const &_t) { new ((void *)m_a) T(_t); } void operator () () const; }; inline void *operator new(__SIZE_TYPE__, void *p) noexcept { return p; } inline CBf g_Bf;
struct L06 { CBf m_f; template <typename F> void s(KA F const &_f) B({ m_f.f_Put(_f); })
	void o() { g_Bf = m_f; } }; inline void L06_u() { int L = 0; L06 k; k.s([&] { ++L; }); k.o(); } // W bytes, by its own function
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'L06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_f' can refer to what 'L06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
struct CFp { void (*m_pf)(void *); void *m_p; }; inline CFp g_Fp;
struct L07 { CFp m_f; void s(KA CV &_f) B({ m_f.m_p = &_f; })
	void o() { g_Fp = m_f; } }; // W
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'L07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_f' can refer to what 'L07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it ho{{.*}}
