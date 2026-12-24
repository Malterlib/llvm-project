// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// The order of a class's members (7.5.4, R287): a member that is given another value before any way out of the function, an exception's and a
// suspension's too, keeps no view at its end; on one way that leaves before that it does.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CObj { int m_n = 0; }; struct CEnd { CObj const *m_p = nullptr; ~CEnd(); };
template <typename t_C> struct DMibEntryContainer(t_C) TCDec { ~TCDec(); void f_Add(DMibKeepsArgument t_C const &_v); DMibReturnsPart() t_C &f_Get(); t_C *m_p; };
void fg_Throws(); void fg_Not() noexcept;
struct S1 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; m_E.m_p = nullptr; } }; // C
struct S2 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; fg_Not(); m_E.m_p = nullptr; } }; // C
struct S3 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; fg_Throws(); m_E.m_p = nullptr; } }; // W the call can throw
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct S4 { CEnd m_E; CObj m_O; void f(bool _b) { m_E.m_p = &m_O; if (_b) return; m_E.m_p = nullptr; } }; // W a way out before
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct S5 { CEnd m_E; CObj m_O; void f(bool _b) { m_E.m_p = &m_O; if (_b) m_E.m_p = nullptr; } }; // W on one way only
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct S6 { CEnd m_E; CObj m_O; void f(bool _b) { m_E.m_p = &m_O; if (_b) m_E.m_p = nullptr; else m_E.m_p = nullptr; } }; // C
struct S7 { CEnd m_E; CEnd m_F; CObj m_O; void f() { m_E.m_p = &m_O; m_F.m_p = nullptr; } }; // W another member
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct S8 { CEnd m_E; CObj m_O; void f() { m_E.m_p = nullptr; m_E.m_p = &m_O; } }; // W the other order
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct S9 { CEnd m_E; CObj m_O; S9 *m_pO; void f() { m_E.m_p = &m_O; m_pO->m_E.m_p = nullptr; } }; // W another object
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct T1 { CEnd m_E; CObj m_O; void f(int _n) { for (int i = 0; i < _n; ++i) { m_E.m_p = &m_O; m_E.m_p = nullptr; } } }; // C
struct T2 { CEnd m_E; CObj m_O; void f(int _n) { for (int i = 0; i < _n; ++i) { m_E.m_p = nullptr; m_E.m_p = &m_O; } } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct T3 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; try { fg_Throws(); } catch (...) { } m_E.m_p = nullptr; } }; // C
struct T4 { CEnd m_E; CObj m_O; void f(bool _b) { m_E.m_p = &m_O; if (_b) throw 1; m_E.m_p = nullptr; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct T5 { CEnd m_E; CObj m_O; T5() { m_E.m_p = &m_O; m_E.m_p = nullptr; } }; // C
struct T6 { TCDec<CEnd> m_V; CObj m_O; void f() { m_V.f_Get().m_p = &m_O; m_V.f_Get().m_p = nullptr; } }; // W another element, for all that is known
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_O' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct T7 { CEnd m_E; CObj m_O; void f(bool _b) { m_E.m_p = &m_O; if (!_b) __builtin_trap(); m_E.m_p = nullptr; } }; // C the program ends
struct T8 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; fg_Throws(); m_E.m_p = nullptr; } }; // C an exception ends the program
void t9() { struct CL { CEnd m_E; CObj m_O; } S; S.m_E.m_p = &S.m_O; S.m_E.m_p = nullptr; } // C a local object's
void u1(bool _b) { struct CL { CEnd m_E; CObj m_O; } S; S.m_E.m_p = &S.m_O; if (_b) return; S.m_E.m_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}

// What can take the value out of the member between the two stores (7.5.2b): only a load that is used at once, a test and a call that looks.
namespace NBetween {
struct CObj { int m_n = 0; int f_N() const noexcept; CObj const *f_This() const noexcept; void f_Set() noexcept; }; struct CEnd { CObj const *m_p = nullptr; int m_k = 0; ~CEnd(); CObj const *f_Get() const noexcept; int f_K() const noexcept; };
extern CObj const *g_p; extern CEnd g_E; extern unsigned long g_n; void fg_Look(CObj const *_p) noexcept; int fg_Num(CObj const *_p, int _n) noexcept; CObj const *fg_Id(CObj const *_p) noexcept; void fg_Two(CObj const *_p, CEnd *_pE) noexcept; void fg_ByRef(CObj const *const &_p) noexcept; void fg_Ref(CObj const &_o) noexcept; void fg_Swap2(CEnd &_a, CEnd &_b) noexcept; void fg_KeepIt(DMibKeepsArgument CObj const *_p) noexcept; void fg_Var(int, ...) noexcept; template <typename F> void fg_Run(F &&_f) noexcept { _f(); } struct CLd { CEnd *m_pE; }; void fg_Lead(CObj const *_p, CLd const &_l) noexcept;
struct A01 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; CObj const *p = m_E.m_p; m_F.m_p = p; m_E.m_p = nullptr; } }; // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A02 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_F.m_p = &*m_E.m_p; m_E.m_p = nullptr; } }; // W dereferenced and taken again
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A03 { CEnd m_F; CEnd m_E; CObj m_O; void f(bool b) noexcept { m_E.m_p = &m_O; m_F.m_p = b ? m_E.m_p : nullptr; m_E.m_p = nullptr; } }; // W a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A04 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { CEnd &r = m_E; m_E.m_p = &m_O; m_F.m_p = r.m_p; m_E.m_p = nullptr; } }; // W read by a reference made before
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A05 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { A05 *p = this; m_E.m_p = &m_O; m_F.m_p = p->m_E.m_p; m_E.m_p = nullptr; } }; // W by a pointer to the object
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A06 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_F.m_p = m_E.f_Get(); m_E.m_p = nullptr; } }; // W a getter
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'm_E' ends before 'm_F' when their object is destroyed, since it is made after it,{{.*}}
struct A07 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_F.m_p = fg_Id(m_E.m_p); m_E.m_p = nullptr; } }; // W given back
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A08 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; fg_Two(m_E.m_p, &m_F); m_E.m_p = nullptr; } }; // W given with what it can be put in
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A09 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; fg_Swap2(m_E, m_F); m_E.m_p = nullptr; } }; // W swapped
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A10 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; fg_KeepIt(m_E.m_p); m_E.m_p = nullptr; } }; // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A11 { CEnd m_E; CObj m_O; CObj const *f() noexcept { m_E.m_p = &m_O; g_p = m_E.m_p; m_E.m_p = nullptr; return nullptr; } }; // W in a global
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A12 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; g_n = reinterpret_cast<unsigned long>(m_E.m_p); m_E.m_p = nullptr; } }; // W as a number
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A13 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; fg_ByRef(m_E.m_p); m_E.m_p = nullptr; } }; // W the place is given
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A14 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; fg_Var(1, m_E.m_p); m_E.m_p = nullptr; } }; // W by an ellipsis
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A15 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; fg_Run([this] { m_F = m_E; }); m_E.m_p = nullptr; } }; // W a closure given away
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A16 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; [&] { m_F = m_E; }(); m_E.m_p = nullptr; } }; // W a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A17 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_F.m_p = m_E.m_p->f_This(); m_E.m_p = nullptr; } }; // W the object gives itself
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A18 { CEnd m_E; CObj m_O; void f(CLd const &_l) noexcept { m_E.m_p = &m_O; fg_Lead(m_E.m_p, _l); m_E.m_p = nullptr; } }; // W given with what leads to a holder
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A19 { CEnd m_F; CEnd m_E; CObj m_O; void f(int n) noexcept { for (int i = 0; i < n; ++i) { if (i) m_F.m_p = m_E.m_p; m_E.m_p = &m_O; } m_E.m_p = nullptr; } }; // W the next time round
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A20 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_F = CEnd(m_E); m_E.m_p = nullptr; } }; // W by a copy
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A21 { CEnd m_a[2]; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_a[1].m_p = m_E.m_p; m_E.m_p = nullptr; } }; // W in an array
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A22 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_E.m_p = m_E.m_p; } }; // W itself again
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A23 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_E.m_p = m_E.m_p + 1; } }; // W a step from it
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct C01 { CEnd m_E; CObj m_O; int f() noexcept { m_E.m_p = &m_O; int n = m_E.m_p->m_n; m_E.m_p = nullptr; return n; } }; // C a number read by it
struct C02 { CEnd m_E; CObj m_O; int f() noexcept { m_E.m_p = &m_O; int n = m_E.m_p->f_N() + fg_Num(m_E.m_p, 1); m_E.m_p = nullptr; return n; } }; // C looks
struct C03 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; if (m_E.m_p && m_E.m_p != &m_O) fg_Look(m_E.m_p); m_E.m_p = nullptr; } }; // C tests
struct C04 { CEnd m_E; CObj m_O; void f() noexcept { CObj const *pOld = m_E.m_p; m_E.m_p = &m_O; m_O.f_Set(); m_E.m_p = pOld; } }; // C saved and given back
struct C05 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_E.m_k = 1; m_O.m_n = m_E.m_k; m_E.m_p = nullptr; } }; // C a number beside it
struct C06 { CEnd m_F; CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; m_F.m_p = nullptr; m_F = CEnd(); m_E.m_p = nullptr; } }; // C another holder, of something else
struct C07 { CEnd m_E; CObj m_O; void f() noexcept { m_E.m_p = &m_O; fg_Ref(*m_E.m_p); m_E.m_p = nullptr; } }; // C the object is looked at
struct C08 { CEnd m_E; CObj m_O; void f(CEnd const &_e) noexcept { m_E.m_p = &m_O; m_E = _e; } }; // C assigned whole
struct C09 { struct CB { CObj const *m_p = nullptr; }; struct CD : CB { int m_n = 0; ~CD(); }; CD m_E; CObj m_O; void f(CD const &_e) noexcept { m_E.m_p = &m_O; m_E = _e; } }; // C by a base
struct B01 { struct CB { CObj const *m_p = nullptr; CB &operator = (CB const &) noexcept; }; struct CD : CB { int m_n = 0; ~CD(); }; CD m_E; CObj m_O; void f(CD const &_e) noexcept { m_E.m_p = &m_O; m_E = _e; } }; // W a base's own assignment
// CHECK-MESSAGES: :[[@LINE-1]]:194: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B02 { struct CB { CObj const *m_p = nullptr; DMibReplacesHeldValue CB &operator = (CB const &) noexcept; }; struct CD { CB m_B; ~CD(); }; CD m_E; CObj m_O; void f(CD const &_e) noexcept { m_E.m_B.m_p = &m_O; m_E = _e; } }; // C a declared one

}
namespace NReviewed {
struct CObj { int m_n = 0; }; extern CObj g_O; bool fg_B(); void fg_Throw(); void fg_Not() noexcept; void fg_Use(CObj const *_p); TCFuture<int> fg_W();
struct CEnd { CObj const *m_p = nullptr; ~CEnd(); void f_Set(DMibKeepsArgument CObj const *_p); DMibReplacesHeldValue void f_Clear() noexcept; void f_Reset() noexcept; }; extern CEnd g_E; void fg_Take(CEnd const &_e) noexcept; void fg_Look(CObj const *_p) noexcept;
struct CThr { CThr &operator = (CThr const &); }; struct CIn { CThr m_T; CEnd m_E; }; struct CIn2 { CEnd m_E; int m_n; }; struct CWr { CObj const *m_p = nullptr; CWr &operator = (CWr const &) noexcept; ~CWr(); }; struct CIn3 { CWr m_W; };
struct B01 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; fg_Throw(); m_E.m_p = nullptr; } }; // W a call that can throw between
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B02 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; try { fg_Throw(); } catch (...) { m_E.m_p = nullptr; throw; } m_E.m_p = nullptr; } }; // C set in the handler too
struct B03 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; try { fg_Throw(); } catch (int) { } m_E.m_p = nullptr; } }; // W another exception leaves
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B04 { CEnd m_E; CObj m_O; TCFuture<int> f() { m_E.m_p = &m_O; co_await fg_W(); m_E.m_p = nullptr; co_return 0; } }; // W a suspension
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B05 { CEnd m_E; CObj m_O; TCFuture<int> f() { m_E.m_p = &m_O; m_E.m_p = nullptr; co_await fg_W(); co_return 0; } }; // C before the suspension
struct B06 { CEnd m_E; CObj m_O; int f() { m_E.m_p = &m_O; if (fg_B()) return 1; m_E.m_p = nullptr; return 0; } }; // W an early return (and fg_B can throw)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B07 { CEnd m_E; CObj m_O; int f(bool b) { m_E.m_p = &m_O; if (b) { m_E.m_p = nullptr; return 1; } m_E.m_p = nullptr; return 0; } }; // C both ways
struct B10 { CEnd m_E; CObj m_O; void f() { m_E.f_Set(&m_O); m_E.f_Clear(); } }; // W the setter can throw before it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B11 { CEnd m_E; CObj m_O; void f() { m_E.f_Set(&m_O); m_E.f_Reset(); } }; // W an undeclared one
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B12 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; m_E = g_E; } }; // C assigned whole, by the compiler's
struct B13 { CIn m_I; CObj m_O; void f(CIn const &_i) { m_I.m_E.m_p = &m_O; m_I = _i; } }; // W the compiler's assignment can throw before it gets there
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_O' ends before 'm_I' when their object is destroyed, since it is made after it,{{.*}}
struct B14 { CIn2 m_I; CObj m_O; void f(CIn2 const &_i) { m_I.m_E.m_p = &m_O; m_I = _i; } }; // C
struct B15 { CIn3 m_I; CObj m_O; void f(CIn3 const &_i) { m_I.m_W.m_p = &m_O; m_I = _i; } }; // W a member's own assignment, undeclared: what it leaves isn't known
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_O' ends before 'm_I' when their object is destroyed, since it is made after it,{{.*}}
struct B16 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; m_E = m_E; } }; // W assigned to itself
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B17 { CEnd m_F; CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; m_F = m_E; m_E.m_p = nullptr; } }; // W copied to another holder between
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B18 { CEnd m_F; CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; m_F.m_p = m_E.m_p; m_E.m_p = nullptr; } }; // W the pointer copied to another holder
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B19 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; fg_Take(m_E); m_E.m_p = nullptr; } }; // W a holder that is given away
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B20 { CEnd m_E; CObj m_O; void g() noexcept; void f() { m_E.m_p = &m_O; g(); m_E.m_p = nullptr; } }; // W another function of the object
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B21 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; fg_Look(m_E.m_p); m_E.m_p = nullptr; } }; // C looked at
struct B22 { CEnd m_E; CObj m_O; static void f(B22 *_p, B22 *_q) { _p->m_E.m_p = &_p->m_O; _p = _q; _p->m_E.m_p = nullptr; } }; // W the pointer leads to another object
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B23 { CEnd m_E; CObj m_O; static void f(B23 *_p) { B23 *p = _p; for (int i = 0; i < 2; ++i) { p[i].m_E.m_p = &p[i].m_O; } p[0].m_E.m_p = nullptr; } }; // ? known miss: elements, then the first one
struct B24 { CEnd m_a[2]; CObj m_O; void f(int i, int j) { m_a[i].m_p = &m_O; m_a[j].m_p = nullptr; } }; // W another element
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_O' ends before 'm_a' when their object is destroyed, since it is made after it,{{.*}}
struct B25 { CEnd m_E; CObj m_O; void f(bool b) { do { m_E.m_p = &m_O; if (b) break; m_E.m_p = nullptr; } while (fg_B()); } }; // W a break
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B26 { CEnd m_E; CObj m_O; void f(bool b) { m_E.m_p = &m_O; if (b) goto L; m_E.m_p = nullptr; L: ; } }; // W a goto
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B27 { CEnd m_E; CObj m_O; void f() { [&] { m_E.m_p = &m_O; m_E.m_p = nullptr; }(); } }; // C in a closure called there
struct B28 { CEnd m_E; CObj m_O; void f() { [&] { m_E.m_p = &m_O; }(); m_E.m_p = nullptr; } }; // C set again after the closure
struct B29 { CEnd m_E; CObj m_O; void f() { m_E.m_p = &m_O; auto l = [this] { m_E.m_p = nullptr; }; (void)l; } }; // W a closure that isn't called
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B30 { CEnd m_E; CObj m_O; void f(bool b) { m_E.m_p = &m_O; b && (m_E.m_p = nullptr); } }; // W a short circuit
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
TCFuture<int> b31() { struct S { CEnd m_E; CObj m_O; } s; s.m_E.m_p = &s.m_O; co_await fg_W(); s.m_E.m_p = nullptr; co_return 0; } // W a local of a coroutine: ended while suspended
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
void b32() { struct S { CEnd m_E; CObj m_O; } s; s.m_E.m_p = &s.m_O; fg_Throw(); s.m_E.m_p = nullptr; } // W a local, an exception
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
void b33() { while (fg_B()) { struct S { CEnd m_E; CObj m_O; } s; s.m_E.m_p = &s.m_O; if (s.m_O.m_n) continue; s.m_E.m_p = nullptr; } } // W a local, continue
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B34 { CEnd m_E; CObj m_O; B34() : m_E{&m_O} { m_E.m_p = nullptr; } }; // C set in the list, cleared in the body
struct B35 { CEnd m_E; CObj m_O; B35() : m_E{&m_O} { fg_Throw(); m_E.m_p = nullptr; } }; // W the constructor throws: the members made end
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B36 { CEnd m_E; CObj m_O; ~B36() { m_E.m_p = &m_O; } }; // W in the destructor itself
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B37 { CEnd m_E; CObj m_O; ~B37() { m_E.m_p = &m_O; fg_Use(m_E.m_p); m_E.m_p = nullptr; } }; // C (fg_Use in a destructor that is noexcept)
struct B38 { CEnd m_E; CObj m_O; CObj m_Q; void f() { m_E.m_p = &m_O; m_E.m_p = &m_Q; } }; // W the second one stays
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_Q' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B39 { union { CObj const *m_a; long m_l; }; CEnd m_E; CObj m_O; B39 *m_pN; void f() { auto &r = m_E; r.m_p = &m_O; r.m_p = nullptr; } }; // ? known: false by a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
}

// A class whose copy is the compiler's and which has a template of an assignment: a move of what is around it uses that one.
namespace NForwards {
struct CWt { CObj const *m_p = nullptr; CWt() = default; CWt(CWt const &) = default; CWt &operator = (CWt const &) = default; template <typename U> CWt &operator = (U &&) noexcept; ~CWt(); }; struct CIn { CWt m_W; };
struct CWm { CObj const *m_p = nullptr; CWm() = default; CWm(CWm &&) = default; CWm &operator = (CWm &&) = default; template <typename U> CWm &operator = (U &&) noexcept; ~CWm(); }; struct CIm { CWm m_W; }; struct CWb : CWt { }; struct CIb { CWb m_W; };
struct A1 { CIn m_I; CObj m_O; void f() noexcept { m_I.m_W.m_p = &m_O; m_I = CIn(); } }; // W the template, which declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_O' ends before 'm_I' when their object is destroyed, since it is made after it,{{.*}}
struct A2 { CIn m_I; CObj m_O; void f(CIn const &_i) noexcept { m_I.m_W.m_p = &m_O; m_I = _i; } }; // C the copy
struct A3 { CIm m_I; CObj m_O; void f() noexcept { m_I.m_W.m_p = &m_O; m_I = CIm(); } }; // C its own move comes before the template
struct A4 { CIb m_I; CObj m_O; void f() noexcept { m_I.m_W.m_p = &m_O; m_I = CIb(); } }; // W of a base, moved as itself
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_O' ends before 'm_I' when their object is destroyed, since it is made after it,{{.*}}
}
