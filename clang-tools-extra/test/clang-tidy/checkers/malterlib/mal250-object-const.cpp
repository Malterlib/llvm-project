// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// The object that a const member function is called on is asked in that function's own body as a parameter to const is
// (KeptConstParameters; R356 (1)): it isn't kept, nor given back but by a result that declares it. W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
struct CIn { int m_V; int m_A[4]; }; struct CObj; inline CObj const *g_pO; inline int const *g_pI; inline CIn const *g_pIn; inline void const *g_v; inline unsigned long g_n; void fg_C(CObj const &_o); void fg_K(DMibKeepsArgument CObj const *_p); template <typename F> void fg_R(DMibRunsGivenFunctionInPlace F &&_f) { _f(); }
struct CView { int const *m_p; }; struct CLink { CObj const *m_pO; };
struct CObj { int m_V; CIn m_In; int *m_pP; mutable CObj const *m_pSelf; static CObj const *ms_p; CObj *m_pOther; NMib::NStr::CStr m_S;
	int a01() const { return m_V; } // C a number
	int const &a02() const { return m_V; } // W a member returned, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'a02' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but it, or a part of it, is returned here; declare 'a02' DMibReturnsPart() if the result is meant to refer to {{.*}}
	DMibReturnsPart() int const &a03() const { return m_V; } // C declared
	int const *a04() const { return &m_In.m_A[1]; } // W a part of a member
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'a04' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but it, or a part of it, is returned here; declare 'a04' DMibReturnsPart() if the result is meant to refer to {{.*}}
	int *a05() const { return m_pP; } // C what it holds: content
	CObj const &a06() const { return *this; } // W itself
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'a06' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but it, or a part of it, is returned here; declare 'a06' DMibReturnsPart() if the result is meant to refer to {{.*}}
	DMibReturnsPart() CObj const &a07() const { return *this; } // C
	void a08() const { g_pO = this; } // W kept in a global
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'a08' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pO', which never ends; keep it only in local vari{{.*}}
	void a09() const { ms_p = this; } // W in a static of its class
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'a09' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'ms_p', which never ends; keep it only in local vari{{.*}}
	void a10() const { g_pI = &m_In.m_V; } // W a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'a10' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pI', which never ends; keep it only in local vari{{.*}}
	void a11() const { m_pSelf = this; } // C in itself
	void a12() const { m_pOther->m_pSelf = this; } // W in another object
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'a12' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in another object; keep it only in local variables, or {{.*}}
	void a13(CLink &_l) const { _l.m_pO = this; } // W in what it is given
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'a13' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in what '_l' leads to; keep it only in local variables,{{.*}}
	void a14() const { fg_K(this); } // W given to one that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'a14' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'fg_K', which keeps it; keep it only{{.*}}
	void a15() const { fg_C(*this); } // C given to const
	void a16() const { [&] { g_pO = this; }(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'a16' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pO', which never ends; keep it only in local vari{{.*}}
	void a17() const { fg_R([this] { g_pIn = &m_In; }); } // W in a closure that is run
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'a17' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pIn', which never ends; keep it only in local var{{.*}}
	auto a18() const { return [this] { return m_V; }; } // W a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'a18' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is held here by what is returned; declare 'a18' DMibReturnsPart() if{{.*}}
	void a19() const { throw this; } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'a19' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is thrown here; keep it only in local variables, or don't declare 'a{{.*}}
	CView a20() const { return {&m_V}; } // W held by the result
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'a20' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is held here by what is returned; declare 'a20' DMibReturnsPart() if{{.*}}
	DMibReturnsPart() CView a21() const { return {&m_V}; } // C declared
	bool a22(CObj const &_o) const { return this == &_o || &_o < this; } // C compared
	void a23() const { CObj const *p = this; p = nullptr; g_pO = p; } // C a name that is given another value
	void a24() const { CObj const *p = this; if (m_V) p = m_pOther; g_pO = p; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'a24' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pO', which never ends; keep it only in local vari{{.*}}
	void a25() const { static CObj const *s_p = this; } // W in a static local
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'a25' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 's_p', which never ends; keep it only in local varia{{.*}}
	void a26() const { g_n = (unsigned long)this; } // W as a number
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'a26' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_n', which never ends; keep it only in local varia{{.*}}
	void b01() { g_pO = this; } // C not const: nobody trusts it
	static void b02(CObj const *_p) { g_v = _p; } // W (its parameter's row)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
	CObj(CObj const &); CObj() { g_pO = this; } // C a constructor
	~CObj() { g_pO = this; } // C
	DMibUnverified void b03() const { g_pO = this; } // C taken as declared
	template <typename T> T const &c01() const { return m_V; } // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'c01' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but it, or a part of it, is returned here; declare 'c01' DMibReturnsPart() if the result is meant to refer to {{.*}}
	CObj operator - () const { return *this; } // C a copy
	int const &operator [] (int _i) const { return m_In.m_A[_i]; } // W an operator
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'operator[]' is const, by which callers trust that the object it is called on isn't kept beyond{{.*}}but it, or a part of it, is returned here; declare 'operator[]' DMibReturnsPart() if the result is meant to re{{.*}}
	void d01(this CObj const &_Self) { g_pO = &_Self; } // W an explicit object parameter
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_Self' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can b{{.*}}
	int const &d02(this CObj const &_Self) { return _Self.m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_Self' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRe{{.*}}
	int const &d03(DMibReturnsPart() this CObj const &_Self) { return _Self.m_V; } // C declared
	void d04(this CObj &_Self) { g_pO = &_Self; } }; // C not to const
template int const &CObj::c01<int>() const;
struct CBase { int m_V; virtual int const &f_V() const = 0; }; struct CDer : CBase { int const &f_V() const override { return m_V; } }; // W an override; a member of its base
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'f_V' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but it, or a part of it, is returned here; declare 'f_V' DMibReturnsPart() if the result is meant to refer to {{.*}}
template <typename T> struct TCBox { T m_T; T const &f_Get() const { return m_T; } }; inline int u(TCBox<int> const &_b) { return _b.f_Get(); } // W a class template's
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'f_Get' is const, by which callers trust that the object it is called on isn't kept beyond the {{.*}}but it, or a part of it, is returned here; declare 'f_Get' DMibReturnsPart() if the result is meant to refer t{{.*}}
inline auto g_f = [v = 1] () { return &v; }; // C ? a closure's own copy: another row
// What holds it: the message names the way, and the word that answers it (R356 (1), the review).
struct CObk; struct CHold { CObk const *m_p = nullptr; CHold() = default; CHold(DMibKeepsArgument CObk const &_o) : m_p(&_o) {} void f_Set(DMibKeepsArgument CObk const *_p) { m_p = _p; } }; struct CRefs { CObk const &m_r; int m_n; }; inline CHold g_H; inline CObk const *g_pk; inline int const *g_pki;
struct CObk { int m_V; mutable CHold m_Mut; CHold *m_pH; mutable CHold m_aH[2]; struct CSub { mutable CHold m_h; }; CSub m_Sub;
	CHold h01() const { return CHold(*this); } // W held by the result, by a constructor that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'h01' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is held here by what is returned; declare 'h01' DMibReturnsPart() if{{.*}}
	CRefs h02() const { return {.m_r{*this}, .m_n = 1}; } // W by a reference of the result
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'h02' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is held here by what is returned; declare 'h02' DMibReturnsPart() if{{.*}}
	CHold h03() const { CHold l; l.f_Set(this); return l; } // W by a local that is returned
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'h03' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is held here by what is returned; declare 'h03' DMibReturnsPart() if{{.*}}
	DMibReturnsPart() CRefs h04() const { return {*this, 1}; } // C declared
	void h05() const { m_Mut.f_Set(this); m_aH[1].f_Set(this); m_Sub.m_h.f_Set(this); } // W a row, right as long as the holder stays: whether it leaves isn't followed
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'h05' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: 'h05' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:77: warning: 'h05' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void h06() const { m_pH->f_Set(this); } // W to a holder that isn't its own
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'h06' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void h07() const { g_H.f_Set(this); } // W to a global one
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'h07' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void h08() const { CHold l; l.f_Set(this); } // C to a local one
	void h09(CObk const &_o) const { _o.m_Mut.f_Set(this); } // W to another object's
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'h09' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void k01() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); g_pk = this; }; k(1); } // W a closure that runs itself
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'k01' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pk', which never ends; keep it only in local vari{{.*}}
	void k02() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); g_pki = &m_V; }; k(1); } // W a part, there
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'k02' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pki', which never ends; keep it only in local var{{.*}}
	void k03() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); m_Mut.m_p = this; m_Mut.m_p = this; }; k(1); } // C in itself, there
	void k04() const { CObk const *l = nullptr; auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); l = this; }; k(1); } // C in a local of the function
	void k05() const { auto k = [v = 1](this auto &&_s, int n) -> int { return n ? _s(n - 1) : v; }; k(1); } // C its own capture is no part of the object
	void k06() { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); g_pk = this; }; k(1); } // C not const
	static void k07(CObk const &_x) { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); g_pk = &_x; }; k(1); } // W the twin, a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: '_x' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
	template <int t_n> void m01() const { g_pk = this; } // W one place, one report
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm01' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pk', which never ends; keep it only in local vari{{.*}}
	template <typename T> CHold m02(T) const { return CHold(*this); } }; // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm02' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is held here by what is returned; declare 'm02' DMibReturnsPart() if{{.*}}
inline void u2(CObk const &_o) { _o.m01<1>(); _o.m01<2>(); _o.m01<3>(); _o.m02(1); _o.m02(1l); }
// "In itself" is only a store into a member that is named as one, by value all the way: what is given to a holder of its own can
// leave with it, by a copy that is written, with what is around it, by its bytes, or be shared (R385, R391, R393).
#ifndef DMibOwnedPart
#define DMibOwnedPart [[clang::annotate("malterlib-owned-part")]]
#endif
namespace NOwn
{
	template <typename T> struct TCSharedPointer { DMibOwnedPart T *m_pT; TCSharedPointer(); TCSharedPointer(TCSharedPointer const &); ~TCSharedPointer(); DMibReturnsPart() T *operator -> () const { return m_pT; } DMibReturnsPart() T &operator * () const { return *m_pT; } DMibReturnsPart() T *f_Get() const { return m_pT; } };
	template <typename T> struct TCUniquePointer { DMibOwnedPart T *m_pT; TCUniquePointer(); ~TCUniquePointer(); DMibReturnsPart() T *operator -> () const { return m_pT; } DMibReturnsPart() T &operator * () const { return *m_pT; } };
	template <typename T> struct TCVector { DMibOwnedPart T *m_pT; TCVector(); TCVector(TCVector const &); ~TCVector(); DMibReturnsPart() T &operator [] (int _i) const { return m_pT[_i]; } };
}
struct COw; struct CHk { COw const *m_p = nullptr; DMibReturnsPart() CHk &f_Me() { return *this; } void f_Set(DMibKeepsArgument COw const *_p) { m_p = _p; } }; inline COw const *g_pw; inline void const *g_pwv; inline CHk g_Hk; inline CHk g_aHk[4]; void fg_Kw(DMibKeepsArgument COw const *_p); void fg_KwR(DMibKeepsArgument COw const &_o); void fg_Kw2(int _n, DMibKeepsArgument COw const *_p); template <typename T> void fg_KwT(DMibKeepsArgument T const *_p); template <int t_n> void fg_KwN(DMibKeepsArgument void const *_p);
struct COw { int m_V; mutable CHk m_Mut; mutable CHk m_aH[4]; struct CSub { mutable CHk m_h; }; CSub m_Sub; struct CWr { COw const *m_p = nullptr; CWr(); CWr(CWr const &_o) : m_p(_o.m_p) {} void f_Set(DMibKeepsArgument COw const *_p) { m_p = _p; } }; mutable CWr m_Hw; NOwn::TCVector<NOwn::TCSharedPointer<CHk>> m_VS; NOwn::TCUniquePointer<NOwn::TCSharedPointer<CHk>> m_US; NOwn::TCSharedPointer<CHk> m_pSh; NOwn::TCUniquePointer<CHk> m_pUn; NOwn::TCVector<CHk> m_Vec; DMibOwnedPart CHk *m_pOwn;
	void s01() const { m_pSh->f_Set(this); } // W in what is shared
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 's01' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s02() const { (*m_pSh).f_Set(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 's02' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s03() const { m_pSh.f_Get()->f_Set(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's03' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s04() const { m_pSh->m_p = this; } // W a store there
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 's04' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in what 'm_pSh' leads to; keep it only in local variabl{{.*}}
	NOwn::TCSharedPointer<CHk> s05() const { m_pSh->f_Set(this); return m_pSh; } // W it is given out as well
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's05' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s06() const { m_pUn->f_Set(this); } // W what it owns alone, by an operator: it can be moved out
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 's06' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s07() const { m_Vec[1].f_Set(this); } // W an element of its vector
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 's07' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s12() const { m_Vec[2].m_p = this; } // W a store there
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 's12' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in what 'm_Vec' leads to; keep it only in local variabl{{.*}}
	NOwn::TCVector<CHk> s13() const { m_Vec[0].f_Set(this); return m_Vec; } // W the copy that leaves has the address
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 's13' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s14() const { m_VS[0]->f_Set(this); } // W what is shared, in a vector of its own
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 's14' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	NOwn::TCSharedPointer<CHk> s15() const { m_VS[0]->f_Set(this); return m_VS[0]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 's15' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s16() const { (*m_US)->f_Set(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 's16' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s17() const { m_VS[0]->m_p = this; } // W a store
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 's17' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in what 'm_VS' leads to; keep it only in local variable{{.*}}
	void s18() const { m_Mut.f_Me().f_Set(this); } // W by a function of the holder
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 's18' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s19() const { m_aH[1].m_p = this; m_Sub.m_h.m_p = this; (&m_Mut)->m_p = this; (*this).m_Mut.m_p = this; const_cast<COw *>(this)->m_Mut.m_p = this; } // C a store, named as a member, by value
	void s20() const { auto &r = m_Mut; r.m_p = this; COw const &o = *this; o.m_Mut.m_p = this; } // C by a reference to it
	void s21(COw const &_o) const { COw const &o = _o; o.m_Mut.m_p = this; } // W by a reference to another object
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 's21' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in what '_o' leads to; keep it only in local variables,{{.*}}
	CHk s22() const { m_Mut.f_Set(this); return m_Mut; } // W where the holder leaves
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 's22' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 's22' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is held here by what is returned; declare 's22' DMibReturnsPart() if{{.*}}
	CHk s23() const { m_aH[1].f_Set(this); return m_aH[1]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 's23' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 's23' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is held here by what is returned; declare 's23' DMibReturnsPart() if{{.*}}
	CHk s24() const { m_Mut.m_p = this; return m_Mut; } // C a row: put there by a store, it leaves by a copy
	NOwn::TCVector<CHk> s28() const { NOwn::TCVector<CHk> l; l[1].f_Set(this); return l; } // C a row: a vector of the function's own leaves with it
	CWr s29() const { m_Hw.f_Set(this); return m_Hw; } // W a holder whose copy constructor is written
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 's29' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	CSub s30() const { m_Sub.m_h.f_Set(this); return m_Sub; } // W what is around it leaves
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 's30' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s31() const { m_aH[1].f_Set(this); __builtin_memcpy(g_aHk, m_aH, sizeof(m_aH)); } // W by its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 's31' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	NOwn::TCSharedPointer<CHk> s32() const { m_pSh.m_pT->f_Set(this); return m_pSh; } // W the pointer of a shared owner, named directly
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 's32' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'f_Set', which keeps it; keep it onl{{.*}}
	void s33() const { m_pSh.m_pT->m_p = this; } // W a store there
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 's33' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in what 'm_pSh' leads to; keep it only in local variabl{{.*}}
	void s25() const { auto p = m_pSh; p->f_Set(this); } // C a row: by a copy of the shared pointer
	void s26() const { (m_V ? m_Mut : m_aH[0]).m_p = this; } // C either
	void s27() const { (m_V ? m_Mut : m_Vec[0]).m_p = this; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 's27' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in what 'm_Vec' leads to; keep it only in local variabl{{.*}}
	void s08() const { m_pOwn->m_p = this; } // W DMibOwnedPart says that it is owned, by one or shared
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 's08' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in what 'm_pOwn' leads to; keep it only in local variab{{.*}}
	void s09() const { CHk l; l.f_Set(this); m_Mut = l; } // W a row: by a copy into its own
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 's09' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here by a copy of what holds it; keep it only in local varia{{.*}}
	void s10() const { CHk l; l.f_Set(this); g_Hk = l; } // W by a copy into another
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 's10' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here by a copy of what holds it; keep it only in local varia{{.*}}
	void s11() const { thread_local COw const *s_p; s_p = this; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's11' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 's_p', which lasts as long as its thread; keep it on{{.*}}
	void q01() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); fg_Kw(this); }; k(1); } // W the first argument of a function without an object
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'q01' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in another object; keep it only in local variables, or {{.*}}
	void q02() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); fg_KwR(*this); }; k(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'q02' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in another object; keep it only in local variables, or {{.*}}
	void q03() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); fg_Kw2(1, this); }; k(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'q03' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in another object; keep it only in local variables, or {{.*}}
	void q04() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); fg_KwT(&m_V); }; k(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'q04' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in another object; keep it only in local variables, or {{.*}}
	void q05() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); m_pSh->f_Set(this); }; k(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'q05' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in another object; keep it only in local variables, or {{.*}}
	void q06() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); m_aH[1].m_p = this; m_Mut.m_p = this; }; k(1); } // C
	void q07() const { auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); m_pUn->f_Set(this); }; k(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'q07' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in another object; keep it only in local variables, or {{.*}}
	void q08() const { auto k = [p = this](this auto &&_s, int n) -> void { if (n) _s(n - 1); g_pw = p; }; k(1); } // C a row: the object by another name in a closure that calls itself
	void q09() const { auto k = [&r = *this](this auto &&_s, int n) -> void { if (n) _s(n - 1); g_pw = &r; }; k(1); } // C a row
	void q10() const { auto p = this; auto k = [&](this auto &&_s, int n) -> void { if (n) _s(n - 1); g_pw = p; }; k(1); } // C a row
	void q11() const { auto k = [&](this auto &&_s, int n) -> COw const * { if (n) return _s(n - 1); return this; }; g_pw = k(1); } }; // C a row
// One place, one report: a template is named as it is written.
template <typename T> T const *g_pT; template <typename T> struct TCNm { T m_T;
	void n01() const { fg_KwT(&m_T); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'n01' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'fg_KwT', which keeps it; keep it on{{.*}}
	void n02() const { fg_KwN<sizeof(T)>(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'n02' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is given here to parameter 1 of 'fg_KwN', which keeps it; keep it on{{.*}}
	void n03() const { g_pT<T> = &m_T; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'n03' is const, by which callers trust that the object it is called on isn't kept beyond the ca{{.*}}but its address, or that of a part of it, is kept here in 'g_pT', which never ends; keep it only in local vari{{.*}}
	operator T const &() const { return m_T; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'operator const T &' is const, by which callers trust that the object it is called on isn't kep{{.*}}but it, or a part of it, is returned here; declare 'operator const T &' DMibReturnsPart() if the result is mea{{.*}}
inline void u3(TCNm<int> const &_a, TCNm<char> const &_b, TCNm<COw> const &_c) { _a.n01(); _b.n01(); _c.n01(); _a.n02(); _b.n02(); _c.n02(); _a.n03(); _b.n03(); _c.n03(); (void)static_cast<int const &>(_a); (void)static_cast<char const &>(_b); (void)static_cast<COw const &>(_c); }
