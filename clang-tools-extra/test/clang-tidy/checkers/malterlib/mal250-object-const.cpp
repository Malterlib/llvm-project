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
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'a02' is const, by which callers trust that the object it is called on isn't kept beyond the call, but it, or a part of it, is returned here; declare {{.*}}
	DMibReturnsPart() int const &a03() const { return m_V; } // C declared
	int const *a04() const { return &m_In.m_A[1]; } // W a part of a member
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'a04' is const, by which callers trust that the object it is called on isn't kept beyond the call, but it, or a part of it, is returned here; declare {{.*}}
	int *a05() const { return m_pP; } // C what it holds: content
	CObj const &a06() const { return *this; } // W itself
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'a06' is const, by which callers trust that the object it is called on isn't kept beyond the call, but it, or a part of it, is returned here; declare {{.*}}
	DMibReturnsPart() CObj const &a07() const { return *this; } // C
	void a08() const { g_pO = this; } // W kept in a global
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'a08' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a09() const { ms_p = this; } // W in a static of its class
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'a09' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a10() const { g_pI = &m_In.m_V; } // W a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'a10' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a11() const { m_pSelf = this; } // C in itself
	void a12() const { m_pOther->m_pSelf = this; } // W in another object
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'a12' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a13(CLink &_l) const { _l.m_pO = this; } // W in what it is given
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'a13' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a14() const { fg_K(this); } // W given to one that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'a14' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a15() const { fg_C(*this); } // C given to const
	void a16() const { [&] { g_pO = this; }(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'a16' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a17() const { fg_R([this] { g_pIn = &m_In; }); } // W in a closure that is run
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'a17' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	auto a18() const { return [this] { return m_V; }; } // W a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'a18' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a19() const { throw this; } // W thrown
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'a19' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	CView a20() const { return {&m_V}; } // W held by the result
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'a20' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	DMibReturnsPart() CView a21() const { return {&m_V}; } // C declared
	bool a22(CObj const &_o) const { return this == &_o || &_o < this; } // C compared
	void a23() const { CObj const *p = this; p = nullptr; g_pO = p; } // C a name that is given another value
	void a24() const { CObj const *p = this; if (m_V) p = m_pOther; g_pO = p; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'a24' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a25() const { static CObj const *s_p = this; } // W in a static local
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'a25' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void a26() const { g_n = (unsigned long)this; } // W as a number
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'a26' is const, by which callers trust that the object it is called on isn't kept beyond the call, but its address, or that of a part of it, is kept h{{.*}}
	void b01() { g_pO = this; } // C not const: nobody trusts it
	static void b02(CObj const *_p) { g_v = _p; } // W (its parameter's row)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
	CObj(CObj const &); CObj() { g_pO = this; } // C a constructor
	~CObj() { g_pO = this; } // C
	DMibUnverified void b03() const { g_pO = this; } // C taken as declared
	template <typename T> T const &c01() const { return m_V; } // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'c01<int>' is const, by which callers trust that the object it is called on isn't kept beyond the call, but it, or a part of it, is returned here; dec{{.*}}
	CObj operator - () const { return *this; } // C a copy
	int const &operator [] (int _i) const { return m_In.m_A[_i]; } // W an operator
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'operator[]' is const, by which callers trust that the object it is called on isn't kept beyond the call, but it, or a part of it, is returned here; d{{.*}}
	void d01(this CObj const &_Self) { g_pO = &_Self; } // W an explicit object parameter
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_Self' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can b{{.*}}
	int const &d02(this CObj const &_Self) { return _Self.m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_Self' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRe{{.*}}
	int const &d03(DMibReturnsPart() this CObj const &_Self) { return _Self.m_V; } // C declared
	void d04(this CObj &_Self) { g_pO = &_Self; } }; // C not to const
template int const &CObj::c01<int>() const;
struct CBase { int m_V; virtual int const &f_V() const = 0; }; struct CDer : CBase { int const &f_V() const override { return m_V; } }; // W an override; a member of its base
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'f_V' is const, by which callers trust that the object it is called on isn't kept beyond the call, but it, or a part of it, is returned here; declare {{.*}}
template <typename T> struct TCBox { T m_T; T const &f_Get() const { return m_T; } }; inline int u(TCBox<int> const &_b) { return _b.f_Get(); } // W a class template's
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'f_Get' is const, by which callers trust that the object it is called on isn't kept beyond the call, but it, or a part of it, is returned here; declar{{.*}}
inline auto g_f = [v = 1] () { return &v; }; // C ? a closure's own copy: another row
