// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Only declared. The fourth reviewer's: what kinds of members can hold what is kept.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#define I(...) : __VA_ARGS__ {}
#else
#define B(...) ;
#define I(...) ;
#endif
#define KA DMibKeepsArgument
inline void *operator new(__SIZE_TYPE__, void *p) noexcept { return p; } extern "C" void *memcpy(void *, void const *, __SIZE_TYPE__);
struct CFo { CFo(); template <typename F> CFo(KA F const &_f); CFo(CFo const &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; }; struct CV { CFo m_f; int m_n = 0; };
struct CHb { virtual ~CHb(); }; template <typename F> struct CHi : CHb { F m_f; CHi(F const &_f) : m_f(_f) {} };
#define U(K) inline void K##_u() { int L = 0; K k; k.s([&] { ++L; }); k.o(); }
struct CAc { char m_a[32]; }; inline CAc g_Ac; struct CAu { alignas(8) unsigned char m_a[32]; }; inline CAu g_Au; struct CAl { unsigned long m_a[4]; }; inline CAl g_Al; struct CAnest { CAc m_c; int m_n; }; inline CAnest g_An; enum class EB : unsigned char { }; struct CAe { EB m_a[32]; }; inline CAe g_Ae; struct CAs { signed char m_a[32]; }; inline CAs g_As; inline unsigned char g_aRaw[32]; struct CA8 { char8_t m_a[32]; }; inline CA8 g_A8;
struct CRf { CHb &m_r; CRf(CHb &_r) : m_r(_r) {} CRf(CRf const &); }; inline CRf *g_pRf; template <typename T> struct TCOw { TCOw(); TCOw(T *_p); TCOw(TCOw const &); TCOw &operator = (TCOw const &); T *operator -> () const; }; inline TCOw<CHb> g_Ow; template <typename T> struct TCOwP { T *m_p; TCOwP(); TCOwP(T *_p); TCOwP(TCOwP const &); TCOwP &operator = (TCOwP const &); }; inline TCOwP<CHb> g_OwP; union CUn { void *m_p; char m_a[32]; }; inline CUn g_Un; union CUc { char m_a[32]; long m_l; }; inline CUc g_Uc; template <typename T> struct TCOnly; inline TCOnly<int> *g_pOnly; struct CNamed; inline CNamed *g_pNamed; struct CPfv { void (*m_pf)(); }; struct CHnp { int m_k; }; template <typename F> struct CHin : CHnp { F m_f; CHin(F const &_f) : m_f(_f) {} }; inline CHnp *g_pHnp; struct CInt { unsigned long m_p; }; inline CInt g_Int; struct CVar { alignas(8) char m_a[32]; int m_iWhich = 0; template <typename T> void f_Set(KA T const &_t) B({ new ((void *)m_a) T(_t); }) }; inline CVar g_Var; struct CIo { char m_a[32]; void (*m_pfRun)(void *); }; inline CIo g_Io;
#define PUT(M) template <typename F> void s(KA F const &_f) B({ new ((void *)&M) F(_f); })
struct R01 { CAc m_f; PUT(m_f)
	void o() { g_Ac = m_f; } }; U(R01) // C known limit (a defect), silent: a closure in a char buffer
struct R02 { CAu m_f; PUT(m_f)
	void o() { g_Au = m_f; } }; U(R02) // W unsigned char
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'R02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R03 { CAl m_f; PUT(m_f)
	void o() { g_Al = m_f; } }; U(R03) // C known limit (a defect), silent: an array of unsigned long
struct R04 { CAnest m_f; PUT(m_f)
	void o() { g_An = m_f; } }; U(R04) // C known limit (a defect), silent: a char buffer in a member of a member
struct R05 { CAe m_f; PUT(m_f)
	void o() { g_Ae = m_f; } }; U(R05) // C known limit (a defect), silent: an enum of bytes
struct R06 { CAs m_f; PUT(m_f)
	void o() { g_As = m_f; } }; U(R06) // C known limit (a defect), silent: signed char
struct R07 { alignas(8) unsigned char m_a[32]; PUT(m_a)
	void o() { memcpy(g_aRaw, m_a, 32); } }; U(R07) // C known limit (a defect), silent: a raw array member, copied by its bytes
struct R08 { TCOw<CHb> m_f; template <typename F> void s(KA F const &_f) B({ m_f = new CHi<F>(_f); })
	void o() { g_Ow = m_f; } }; U(R08) // C known limit (a defect), silent: an owner of an interface that shows no pointer
struct R09 { TCOwP<CHb> m_f; template <typename F> void s(KA F const &_f) B({ m_f = new CHi<F>(_f); })
	void o() { g_OwP = m_f; } }; U(R09) // W one that shows it
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_f' can refer to what 'R09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R10 { CHb &m_r; template <typename F> R10(KA F const &_f) I(m_r(*new CHi<F>(_f)))
	void o() { g_pRf = new CRf(m_r); } }; inline void R10_u() { int L = 0; R10 k([&] { ++L; }); k.o(); } // W an interface by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_r' can refer to what 'R10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R11 { CUn m_f; PUT(m_f)
	void o() { g_Un = m_f; } }; U(R11) // W a union with a void pointer
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_f' can refer to what 'R11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R12 { CUc m_f; PUT(m_f)
	void o() { g_Uc = m_f; } }; U(R12) // C known limit (a defect), silent: a union of bytes and a number
struct R13 { TCOnly<int> *m_p; template <typename F> void s(KA F const &_f) B({ m_p = (TCOnly<int> *)new F(_f); })
	void o() { g_pOnly = m_p; } }; U(R13) // W a class template only named
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_p' can refer to what 'R13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R14 { CNamed *m_p; template <typename F> void s(KA F const &_f) B({ m_p = (CNamed *)new F(_f); })
	void o() { g_pNamed = m_p; } }; U(R14) // W a class only named
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_p' can refer to what 'R14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R15 { CHnp *m_p; template <typename F> void s(KA F const &_f) B({ m_p = new CHin<F>(_f); })
	void o() { g_pHnp = m_p; } }; U(R15) // C known limit (a defect), silent: a base without virtual functions
struct R16 { CVar m_f; template <typename F> void s(KA F const &_f) B({ m_f.f_Set(_f); })
	void o() { g_Var = m_f; } }; U(R16) // W an any of char bytes, its setter declared to keep
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_f' can refer to what 'R16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R17 { CIo m_f; PUT(m_f)
	void o() { g_Io = m_f; } }; U(R17) // C known limit (a defect), silent: char bytes beside a function pointer
struct R18 { CHb *m_a[2]; template <typename F> void s(KA F const &_f) B({ m_a[0] = new CHi<F>(_f); })
	void o() { extern CHb *g_apHb[2]; g_apHb[0] = m_a[0]; } }; U(R18) // W an array of interfaces
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_a' can refer to what 'R18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R19 { CA8 m_f; PUT(m_f)
	void o() { g_A8 = m_f; } }; U(R19) // C known limit (a defect), silent: char8_t
struct R20 { void *m_p; template <typename F> void s(KA F const &_f) B({ m_p = new F(_f); })
	void o() { extern void *g_pVoid; g_pVoid = m_p; } }; U(R20) // W a raw void pointer
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' can refer to what 'R20' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct R21 { CFo m_f; CAc m_Text; template <typename F> void s(KA F const &_f) B({ m_f = _f; })
	void o() { g_Ac = m_Text; } }; U(R21) // C a text beside
struct R22 { CFo m_f; int m_a[4]; template <typename F> void s(KA F const &_f) B({ m_f = _f; })
	void o() { extern int g_an[4]; g_an[0] = m_a[0]; } }; U(R22) // C numbers beside
