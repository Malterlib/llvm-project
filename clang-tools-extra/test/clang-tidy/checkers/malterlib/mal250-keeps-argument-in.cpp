// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// DMibKeepsArgumentIn: the member that a parameter is kept in, by declaration: what stores another member in static storage isn't asked, whether the body that binds it is seen or only declared. Without a name every member whose type can hold it.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CThing { int m_n; CThing *m_pNext; }; struct CHas { CThing *m_p; }; struct CText { char *m_p; }; struct COther { int *m_p; }; inline CThing *g_p; inline CHas g_h; inline CText g_t; inline COther g_o; inline int g_n;
struct C1 { C1(DMibKeepsArgumentIn(m_a) CThing &_r); CThing &m_a; CThing *m_pOther; CHas m_h; CText m_t; void f_O() { g_p = m_pOther; } void f_H() { g_h = m_h; } void f_T() { g_t = m_t; } }; // C the others
struct W1 { W1(DMibKeepsArgumentIn(m_a) CThing &_r); CThing &m_a; CThing *m_pOther; void f_A() { g_p = &m_a; } }; struct W1s { W1s(DMibKeepsArgumentIn(m_a) CThing &_r) : m_a(_r) { } CThing &m_a; CThing *m_pOther; void f_A() { g_p = &m_a; } }; // W the one that is named, only declared and seen
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_a' can refer to what 'W1' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:233: warning: 'm_a' can refer to what 'W1s' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct C1s { C1s(DMibKeepsArgumentIn(m_a) CThing &_r) : m_a(_r) { } CThing &m_a; CThing *m_pOther; void f_O() { g_p = m_pOther; } }; // C the other, seen
struct W2 { W2(DMibKeepsArgumentIn(m_a) DMibKeepsArgumentIn(m_h) CThing &_r); CThing &m_a; CHas m_h; CThing *m_pOther; void f_H() { g_h = m_h; } }; // W two names
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'm_h' can refer to what 'W2' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
struct C2 { C2(DMibKeepsArgumentIn(m_a) DMibKeepsArgumentIn(m_h) CThing &_r); CThing &m_a; CHas m_h; CThing *m_pOther; void f_O() { g_p = m_pOther; } }; // C two names, the third
struct W3 { W3(DMibKeepsArgument CThing &_r); CThing &m_a; CHas m_h; void f_H() { g_h = m_h; } }; struct W3s { W3s(DMibKeepsArgument CThing &_r) : m_a(_r) { } CThing &m_a; CHas m_h; void f_H() { g_h = m_h; } }; // W no name: each that can hold it, seen or not
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_h' can refer to what 'W3' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:202: warning: 'm_h' can refer to what 'W3s' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct C3 { C3(DMibKeepsArgument CThing &_r); CThing &m_a; CText m_t; COther m_o; int m_n; void f_T() { g_t = m_t; g_o = m_o; g_n = m_n; } }; // C types that can't
struct C4 { C4(DMibKeepsArgumentIn(m_a) CThing &_r); CThing &m_a; CHas m_h; void f_Set(CHas const &_h) { m_h = _h; } void f_H() { g_h = m_h; } }; struct W4 { W4(DMibKeepsArgumentIn(m_a) CThing &_r); CThing &m_a; CHas m_h; void f_Set(DMibKeepsArgument CHas const &_h) { m_h = _h; } void f_H() { g_h = m_h; } }; // W another parameter without a name
// CHECK-MESSAGES: :[[@LINE-1]]:301: warning: 'm_h' can refer to what 'W4' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
struct CBase { CBase(DMibKeepsArgumentIn(m_b) CThing &_r); CThing &m_b; }; struct C5 : CBase { C5(DMibKeepsArgumentIn(m_b) CThing &_r) : CBase(_r) { } CThing *m_pOther; void f_O() { g_p = m_pOther; } }; // C a member of the base is named
struct W5 : CBase { W5(DMibKeepsArgumentIn(m_b) CThing &_r) : CBase(_r) { } CThing *m_pOther; void f_B() { g_p = &m_b; } }; // W the base's
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'm_b' can refer to what 'W5' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
template <typename T> struct TC6 { TC6(DMibKeepsArgumentIn(m_a) T &_r) : m_a(_r) { } T &m_a; T *m_pOther; void f_O() { g_p = m_pOther; } }; template struct TC6<CThing>; // C a template's
struct COneB { int *m_p; }; struct COneL : COneB { CThing *m_pL; }; struct COneR : COneB { int *m_pR; }; inline COneR g_r; struct C7 { C7(DMibKeepsArgument COneL &_r); COneL &m_l; COneR m_r; void f_R() { g_r = m_r; } }; // C a base of both tells nothing
struct COneD : CHas { }; inline COneD g_d; struct W7 { W7(DMibKeepsArgument CHas const &_h); COneD m_d; void f_D() { g_d = m_d; } }; // W derived from what is kept
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'm_d' can refer to what 'W7' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
struct U1 { U1(DMibKeepsArgumentIn(m_pA) CThing &_r) { m_pA = &_r; } union { CThing *m_pA; void *m_pB; }; CThing *m_pOther; void f_A() { g_p = m_pA; } }; struct U2 { U2(DMibKeepsArgumentIn(m_pA) CThing &_r); union { CThing *m_pA; void *m_pB; }; void f_B() { g_p = static_cast<CThing *>(m_pB); } }; // W in an anonymous union, whose members are one place
// CHECK-MESSAGES: :[[@LINE-1]]:144: warning: 'm_pA' can refer to what 'U1' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:265: warning: 'm_pB' can refer to what 'U2' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct U3 { U3(DMibKeepsArgumentIn(m_pA) CThing &_r) { m_pB = &_r; } union { CThing *m_pA; void *m_pB; }; CThing *m_pOther; void f_O() { g_p = m_pOther; } }; // C beside it
// a member that can hold anything
struct CHb { virtual ~CHb(); }; template <typename F> struct CHi : CHb { F m_f; CHi(F const &_f) : m_f(_f) {} }; struct CF2 { CHb *m_p; CF2(); CF2(CHb *_p); CF2(CF2 const &); CF2 &operator = (CF2 const &); void operator () () const; }; inline CF2 g_f2; inline CHb *g_pHb; inline void *operator new(__SIZE_TYPE__, void *p) noexcept { return p; }
struct CBy { alignas(8) unsigned char m_a[32]; void operator () () const; }; inline CBy g_By; struct CBo { alignas(8) unsigned char m_a[32]; }; inline CBo g_Bo;
struct E1 { CF2 m_f; template <typename F> void s(DMibKeepsArgument F const &_f) { m_f = CF2(new CHi<F>(_f)); } void o() { g_f2 = m_f; } }; inline void fg_E1() { int L = 0; E1 k; k.s([&] { ++L; }); k.o(); } // W by a base pointer
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'm_f' can refer to what 'E1' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
struct E2 { CF2 m_f; template <typename F> void s(DMibKeepsArgument F const &_f); void o() { g_f2 = m_f; } }; inline void fg_E2() { int L = 0; E2 k; k.s([&] { ++L; }); k.o(); } // W the same, only declared
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_f' can refer to what 'E2' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
struct E3 { CBy m_f; template <typename F> void s(DMibKeepsArgument F const &_f) { new ((void *)m_f.m_a) F(_f); } void o() { g_By = m_f; } }; inline void fg_E3() { int L = 0; E3 k; k.s([&] { ++L; }); k.o(); } // W in bytes
// CHECK-MESSAGES: :[[@LINE-1]]:133: warning: 'm_f' can refer to what 'E3' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
struct E4 { CBo m_f; void s(DMibKeepsArgument CThing &_f); void o() { g_Bo = m_f; } }; struct E5 { CHb *m_p; void s(DMibKeepsArgument CThing &_f); void o() { g_pHb = m_p; } }; // W bytes of a class that isn't called; an interface
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_f' can refer to what 'E4' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:167: warning: 'm_p' can refer to what 'E5' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
struct E6 { CF2 m_f; void s(DMibKeepsArgumentIn(m_p) CThing &_f); CThing *m_p; void o() { g_f2 = m_f; } }; // C the name answers it
// the function's own body: put directly into no other member
struct B1 { B1(DMibKeepsArgumentIn(m_a) CThing &_r) : m_a(_r) { } CThing &m_a; CThing *m_pOther; void f_Set(DMibKeepsArgumentIn(m_pOther) CThing *_p) { m_pOther = _p; } }; // C where it says
struct B2 { B2(DMibKeepsArgumentIn(m_a) CThing &_r) : m_a(_r), m_pOther(&_r) { } CThing &m_a; CThing *m_pOther; }; // W a member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_r' is declared to be kept in 'm_a' (DMibKeepsArgumentIn), but here it is put into 'm_pOther', a member that it doesn't name, so what gives 'm_pOther{{.*}}
struct B3 { B3(DMibKeepsArgumentIn(m_a) CThing &_r) : m_a(_r) { m_h.m_p = &_r; } CThing &m_a; CHas m_h; }; // W an assignment to a part of one
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_r' is declared to be kept in 'm_a' (DMibKeepsArgumentIn), but here it is put into 'm_h', a member that it doesn't name, so what gives 'm_h' out isn'{{.*}}
struct B4 { B4(DMibKeepsArgumentIn(m_a) CThing &_r) : m_a(_r), m_h{&_r} { } CThing &m_a; CHas m_h; }; // W made of its members
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_r' is declared to be kept in 'm_a' (DMibKeepsArgumentIn), but here it is put into 'm_h', a member that it doesn't name, so what gives 'm_h' out isn'{{.*}}
struct B5 { CThing *m_p; CThing *m_q; void f_Set(DMibKeepsArgumentIn(m_p) CThing *_p) { CThing *p = _p; m_p = p; m_q = p; } }; // W a plain copy of it
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: '_p' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_q', a member that it doesn't name, so what gives 'm_q' out isn'{{.*}}
struct CL { void f_Add(DMibKeepsArgument CThing *_p); void f_Has(CThing *_p); CThing *m_p; }; struct B6 { CThing *m_p; CL m_l; void f_Set(DMibKeepsArgumentIn(m_p) CThing *_p) { m_p = _p; m_l.f_Add(_p); } }; // W a call that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:198: warning: '_p' is declared to be kept in 'm_p' (DMibKeepsArgumentIn), but here it is put into 'm_l', a member that it doesn't name, so what gives 'm_l' out isn'{{.*}}
struct B7 { CThing *m_p; CL m_l; bool m_b; int m_n; CText m_t; CThing *m_q; void f_Set(DMibKeepsArgumentIn(m_p) CThing *_p) { m_p = _p; m_b = _p; m_n = _p->m_n; m_q = nullptr; } }; // C a truth, a number, nothing
struct B8 { CF2 m_f; CF2 m_g; void f_Set(DMibKeepsArgumentIn(m_f) CF2 const &_f) { m_f = _f; m_g = _f; } }; // W a function object
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_f' is declared to be kept in 'm_f' (DMibKeepsArgumentIn), but here it is put into 'm_g', a member that it doesn't name, so what gives 'm_g' out isn'{{.*}}
struct B10 { B10(DMibKeepsArgument CThing &_r) : m_a(_r), m_pOther(&_r) { m_h.m_p = &_r; } CThing &m_a; CThing *m_pOther; CHas m_h; }; // C no name: each of them is asked
// not judged here: a call that declares nothing, a pointer to the member, a closure, another function of the object, a local that is assigned again
struct N1 { CThing *m_p; CL m_l; CThing *m_q; void f_Other(CThing *_p) { m_q = _p; } void f_1(DMibKeepsArgumentIn(m_p) CThing *_p) { m_l.f_Has(_p); } void f_2(DMibKeepsArgumentIn(m_p) CThing *_p) { CThing **p = &m_q; *p = _p; } void f_3(DMibKeepsArgumentIn(m_p) CThing *_p) { [&] { m_q = _p; }(); } void f_4(DMibKeepsArgumentIn(m_p) CThing *_p) { f_Other(_p); } void f_5(DMibKeepsArgumentIn(m_p) CThing *_p) { CThing *p = nullptr; p = _p; m_q = p; } }; // the limits, silent
// misuses
struct M1 { M1(DMibKeepsArgumentIn(m_x) CThing &_r); CThing &m_a; }; // W no such member
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_r' is declared to be kept in 'm_x' (DMibKeepsArgumentIn), which isn't a member of 'M1': it credits nothing{{.*}}
void fg_M2(DMibKeepsArgumentIn(m_a) CThing &_r); struct M3 { static void fs_M(DMibKeepsArgumentIn(m_a) CThing &_r); CThing *m_a; }; // W no object
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '_r' is declared to be kept in a member (DMibKeepsArgumentIn), but that is only for a parameter of a constructor or a member function, stated where it{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:112: warning: '_r' is declared to be kept in a member (DMibKeepsArgumentIn), but that is only for a parameter of a constructor or a member function, stated where it{{.*}}
