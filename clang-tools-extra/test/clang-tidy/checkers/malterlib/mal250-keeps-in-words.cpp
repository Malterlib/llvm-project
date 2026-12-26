// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The fourth reviewer's: the name, the misuses, and the function's own body.
#define SEEN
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
#define KI(m) DMibKeepsArgumentIn(m)
struct CFo { CFo(); template <typename F> CFo(KA F const &_f); CFo(CFo const &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; }; struct CV { CFo m_f; int m_n = 0; }; inline CV g_V; inline CV *g_pV; inline CFo g_f; void fg_Und(CV **_pp, CV *_p); void fg_Set(CV *&_r, CV *_p); struct CSet { CV *m_p; void f_K(KA CV &_r); void f_U(CV &_r); }; inline CSet g_Set;
struct S01 { CV *m_p; CV *m_q; S01(KI(m_p) CV &_r) I(m_p(&_r))
	void o() { g_pV = m_q; } }; // C named, the other given out
struct S02 { CV *m_p; CV *m_q; S02(KI(m_p) CV &_r) I(m_p(&_r))
	void o() { g_pV = m_p; } }; // W named, it given out
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_p' can refer to what 'S02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct S03 { CV *m_p; CV *m_q; S03(KI(m_p) KI(m_q) CV &_r) I(m_p(&_r), m_q(&_r))
	void o() { g_pV = m_q; } }; // W two named
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_q' can refer to what 'S03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct S04 { CV *m_p; CV *m_q; S04(KI(m_x) CV &_r) I(m_p(&_r)) // W misuse, no such member
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_r' is declared to be kept in 'm_x' (DMibKeepsArgumentIn), which isn't a member of 'S04': it credits nothing{{.*}}
	void o() { g_pV = m_q; } }; // W? a name that is no member: all count
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_q' can refer to what 'S04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct S05 { CV *m_p; CV *m_q; S05(KI(m_p) KI(m_x) CV &_r) I(m_p(&_r), m_q(&_r)) // W misuse, no such member
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: '_r' is declared to be kept in 'm_x' (DMibKeepsArgumentIn), which isn't a member of 'S05': it credits nothing{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
	void o() { g_pV = m_q; } }; // C known limit (a defect), silent: the member that was meant, one good name, one that is no member
struct S06b { CV *m_b; }; struct S06 : S06b { CV *m_q; S06(KI(m_b) CV &_r);
	void o() { g_pV = m_b; } }; // W a member of a base
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_b' can refer to what 'S06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct S07 { CV *m_p; static CV *ms_p; S07(KI(ms_p) CV &_r); }; // W misuse, a static member named
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_r' is declared to be kept in 'ms_p' (DMibKeepsArgumentIn), which isn't a member of 'S07': it credits nothing{{.*}}
struct S08 { union { CV *m_p; long m_l; }; CV *m_q; S08(KI(m_p) CV &_r);
	void o() { g_pV = m_p; } }; // W in an anonymous union
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_p' can refer to what 'S08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct S09 { CV *m_p; static void fs(KI(m_p) CV &_r); }; // W misuse, a static function
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_r' is declared to be kept in a member (DMibKeepsArgumentIn), but that is only for a parameter of a constructor or a member function, stated where it{{.*}}
void fg_9(KI(m_p) CV &_r); // W misuse, a function
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_r' is declared to be kept in a member (DMibKeepsArgumentIn), but that is only for a parameter of a constructor or a member function, stated where it{{.*}}
struct S10 { CV *m_p; void s([[clang::annotate("malterlib-keeps-argument-in", "m_p")]] CV &_r); }; // W misuse, the name alone, without the keep
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_r' is declared to be kept in a member (DMibKeepsArgumentIn), but that is only for a parameter of a constructor or a member function, stated where it{{.*}}
struct S11 { CV *m_p; CV *m_q; S11(CV &_r); void s(CV &_r); }; S11::S11(KI(m_p) CV &_r) : m_p(&_r) {} // W misuse, on the definition only
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_r' is declared to be kept in a member (DMibKeepsArgumentIn), but that is only for a parameter of a constructor or a member function, stated where it{{.*}}
template <typename T> struct S12 { T *m_p; T *m_q; S12(KI(m_p) T &_r) I(m_p(&_r))
	void o() { g_pV = m_q; } }; inline void S12_u(CV &v) { S12<CV> s(v); s.o(); } // C a template
struct D01 { CV *m_p; CV *m_q; D01(KI(m_p) CV &_r) : m_q(&_r) {} }; // W a member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct D02 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { m_q = &_r; } }; // W an assignment
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct D03 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { CV *l = &_r; m_q = l; } }; // W a copy in a local
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct D04 { CV m_v; CV m_w; void s(KI(m_v) CV const &_r) { m_w = _r; } }; // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_r' is declared to be kept in 'm_v' (DMibKeepsArgumentIn), but here it is put into 'm_w', a member that it doesn't name, so what gives 'm_w' out isn'{{.*}}
struct D05 { CV m_v; CV m_w; D05(KI(m_v) CV const &_r) : m_w(_r) {} }; // W by value, a member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_r' is declared to be kept in 'm_v' (DMibKeepsArgumentIn), but here it is put into 'm_w', a member that it doesn't name, so what gives 'm_w' out isn'{{.*}}
struct D06 { CV *m_p; CSet m_S; void s(KI(m_p) CV &_r) { m_S.f_K(_r); } }; // W a call declared to keep
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_S', a member that it doesn't name, so what gives 'm_S' out isn'{{.*}}
struct D07 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { for (int i = 0; i < 3; ++i) if (i) m_q = &_r; } }; // W in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct D08 { CV *m_p; CSet m_S; void s(KI(m_p) CV &_r) { m_S.m_p = &_r; } }; // W a member of a member
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_S', a member that it doesn't name, so what gives 'm_S' out isn'{{.*}}
struct D09 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { m_p = &_r; m_q = m_p; } }; // N through the named member
struct D10 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { CV **pp = &m_q; *pp = &_r; } }; // N through a pointer to it
struct D11 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { auto l = [&] { m_q = &_r; }; l(); } }; // N in a closure
struct D12 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { fg_Set(m_q, &_r); } }; // N by a call that declares nothing
struct D13 { CV *m_p; CSet m_S; void s(KI(m_p) CV &_r) { m_S.f_U(_r); } }; // N by a function of the member that declares nothing
struct D14 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r, bool b) { m_q = b ? &_r : nullptr; } }; // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct D15 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { CV *l; l = &_r; m_q = l; } }; // N a local assigned later
struct D16 { CV *m_p; CV *m_a[2]; void s(KI(m_p) CV &_r) { m_a[0] = &_r; } }; // W an element of a member array
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_a', a member that it doesn't name, so what gives 'm_a' out isn'{{.*}}
struct D17 { CV *m_p; D17 *m_pO; void s(KI(m_p) CV &_r) { m_pO->m_p = &_r; } }; // C another object's
struct D18 { CV *m_p; int m_n; void s(KI(m_p) CV &_r) { m_p = &_r; m_n = _r.m_n; } }; // C a number of it
struct D19 { CV *m_p; CFo m_f; void s(KI(m_p) CV &_r) { m_p = &_r; m_f = _r.m_f; } }; // N a part of it
struct D20 { CV *m_p; CV *m_q; D20(KI(m_p) CV &_r) : m_p(&_r), m_q(m_p) {} }; // N from the named member
struct D21 { CV *m_p; CV m_w; void s(KI(m_p) CV &_r) { m_w = static_cast<CV &&>(_r); } }; // W moved into another
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_w', a member that it doesn't name, so what gives 'm_w' out isn'{{.*}}
struct D22 { CV *m_p; struct CIn { CV *m_q; int m_n; } m_I; void s(KI(m_p) CV &_r) { m_I = {&_r, 1}; } }; // W a braced list
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_I', a member that it doesn't name, so what gives 'm_I' out isn'{{.*}}
struct D23 { CFo m_f; CFo m_g; template <typename F> void s(KI(m_f) F const &_f) { m_g = _f; } }; inline void D23_u() { D23 d; int L = 0; d.s([&] { ++L; }); } // W a closure converted into another
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_f' is declared to be kept in 'm_f' (DMibKeepsArgumentIn), but here it is put into 'm_g', a member that it doesn't name, so what gives 'm_g' out isn'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:144: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
struct D24 { CV *m_p; CV *m_q; void s(KI(m_p) CV &_r) { CV &r = _r; m_q = &r; } }; // W a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_r' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct D25 { CV *m_p; CV *m_q; void s(KI(m_p) CV *_p) { (m_q) = (CV *)_p; } }; // W a cast
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_p' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct D26 { CV *m_p; CV *m_q; void s(KI(m_p) CV *_p) { this->m_q = _p, m_p = _p; } }; // W a comma
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct D27 { CV *m_p; CV *m_q; void s(KI(m_p) CV *_p) { m_q = m_p = _p; } }; // W a chain of assignments
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
