// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// The boundaries of a closure whose body is lowered where it runs (the definition's 3.3.7): what a parameter, a temporary, a loan of a runner, a copy and a result are after the run.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "mal250-in-place-std.h"
#define DMibReturnsGivenFunctionResult [[clang::annotate("malterlib-returns-given-function-result")]]
struct CD { int m_V = 0; CD(); CD(CD const &); ~CD(); }; struct CStrV { CStrV(); CStrV(CStrV const &); ~CStrV(); DMibReturnsPart() char const *f_GetStr() const; char *m_p; };
struct CPack { int &m_r; }; namespace std { template <typename F, typename T> constexpr decltype(auto) apply(F &&_f, T &&_t) { return static_cast<F &&>(_f)(_t.m_r); } }
inline int g_n; inline char g_c; inline int const *g_p; inline CD g_D; extern bool g_b; struct CE { int m_i = 0; }; using CMap = TCMap<int, CE>; CD const &fg_Same(DMibReturnsPart() CD const &_d); void fg_Do();
template <typename F> decltype(auto) fg_In(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
template <typename F> decltype(auto) fg_In1(DMibRunsGivenFunctionInPlace F &&_f) { return _f(1); }
template <typename F> decltype(auto) fg_InR(DMibRunsGivenFunctionInPlace DMibReturnsGivenFunctionResult F &&_f) { return _f(); }
// A parameter by value ends with the run.
void a1() { CD V; CD const *p = nullptr; auto l = [&](CD c) { p = &c; }; l(V); g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'c' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'c'{{.*}}
void a2() { CD V; CD const *p = nullptr; [&](CD c) { p = &c; }(V); g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'c' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'c'{{.*}}
void a3() { CD V; CD const *p = nullptr; auto l = [&](CD c) { p = &c; }; std::invoke(l, V); g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'c' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'c'{{.*}}
void a4() { CD V; auto l = [](CD c) -> CD const * { return &c; }; g_n = l(V)->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a5() { CD const *p = &g_D; auto l = [&](CD c) { p = &c; fg_Do(); p = &g_D; }; try { l(g_D); } catch (...) {} g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'c' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'c'{{.*}}
void a6() { CD const *p = nullptr; auto l = [&](CD c) { p = &c; g_n = p->m_V; p = nullptr; }; l(g_D); } // C given another value before it ends
void a7() { CD V; auto l = [&](CD const &c) { CD const *q = &c; g_n = q->m_V; }; l(CD()); } // C
// A temporary, a default argument, what a runner lends for one call.
void b1() { CD const *p = nullptr; auto l = [&](CD const &c) { p = &c; }; l(CD()); g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in what ends no later, o{{.*}}
void b2() { CD const *p = nullptr; auto l = [&](CD const &c = CD()) { p = &c; }; l(); g_n = p->m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in what ends no later, o{{.*}}
void b3() { int const *p = nullptr; fg_In1([&](int const &c) { p = &c; }); g_n = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates{{.*}}
void b4() { CD V; CD const *p = nullptr; auto l = [&](CD const &c) { p = &c; }; l(V); g_n = p->m_V; } // C
void b5() { int L = 0; std::apply([&](int const &c) { g_p = &c; }, CPack{L}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'c' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates{{.*}}
// A copy ends with the closure object.
void c1() { CStrV V; auto l = [c = V] { return c.f_GetStr(); }; char const *p = l(); g_c = *p; } // C
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: the closure's own copy of 'c' ends with the closure, but what refers to it is returned here; keep it only in w{{.*}}
void c2() { CStrV V; char const *p = nullptr; [&, c = V] { p = c.f_GetStr(); }(); g_c = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: the closure's own copy of 'c' ends with the closure, but what refers to it is kept here in 'p'; keep it only i{{.*}}
void c3() { CStrV V; char const *p = nullptr; { auto l = [c = V] { return c.f_GetStr(); }; p = l(); } g_c = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: the closure's own copy of 'c' ends with the closure, but what refers to it is kept here in 'p'; keep it only i{{.*}}
void c4(int const &_c) { [=] { g_p = &_c; }(); } // W the copy, not the parameter
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: the closure's own copy of '_c' ends with the closure, but what refers to it is kept here (stored where it can {{.*}}
// A result is the call's only by the runner's declaration.
struct CTriv { int m_a; }; struct CMade { CTriv m_t; int m_b = 1; CTriv m_u; }; struct CBody { CBody(); }; struct CMember { CBody m_b; }; int fg_Make(); struct CInit { int m_i = fg_Make(); };
struct CA : CActor {
	DMibActorEntries(Destroy) CMap mp_M; DMibSetInConstructor int mp_N = 0; CMap mp_L; DMibActorEntryCleared(mp_L) CE *mp_p = nullptr;
	void d1() { fg_In([&]() -> int & { return mp_N; }) = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_N' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in a la{{.*}}
	void d2() { fg_InR([&]() -> int & { return mp_N; }) = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_N' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'd2'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'mp_N' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in a la{{.*}}
	void d3() { fg_InR([&]() -> CMap & { return mp_M; }).f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	DMibActorPhase(Destroy) void d4() { fg_InR([&]() -> CMap & { return mp_M; }).f_Clear(); } // C
	void d5() { fg_In([&] { mp_p = nullptr; }); mp_L.f_Clear(); } // W it may not run
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	// Without a closure: a construction that runs no written code doesn't disturb a clearing, any other does (R148).
	void f1() { mp_p = nullptr; CTriv t = CTriv(); (void)t; mp_L.f_Clear(); } // C trivial
	void f2() { mp_p = nullptr; CMade t; (void)t; mp_L.f_Clear(); } // C the compiler's, of such, with a default member initializer that calls nothing
	void f3() { mp_p = nullptr; CBody t; (void)t; mp_L.f_Clear(); } // W a body
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void f4() { mp_p = nullptr; CMember t; (void)t; mp_L.f_Clear(); } // W a member with a body
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void f5() { mp_p = nullptr; CInit t; (void)t; mp_L.f_Clear(); } // W a default member initializer that calls
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
};
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CB : CActor { CState mp_S; void e1() { std::invoke([](CState q) { q.m_Items.f_Clear(); }, mp_S); } }; // C the parameter's own copy
// An owner that a parameter gives, pointed at another object: whose object it owns isn't told by the parameter any more.
struct CO : CActor {
	TCSharedPointer<CState> mp_pSh;
	DMibActorPhase(Destroy) void g1(TCSharedPointer<CState> &_p) { auto l = [&] { _p = mp_pSh; }; l(); _p->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here wi{{.*}}
	DMibActorPhase(Destroy) void g2(TCSharedPointer<CState> &_p) { _p = mp_pSh; auto l = [&] { _p->m_Items.f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	DMibActorPhase(Destroy) void g3(TCSharedPointer<CState> &_p) { if (_p.f_Get()) { auto l = [&] { _p->m_Items.f_Clear(); }; l(); } } // C
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
};
// A runner that declares its own result is judged by that.
struct CNode { int m_k = 0; };
struct CTree { template <typename F> DMibReturnsPart() CNode *f_FindOr(DMibRunsGivenFunctionInPlace F &&_f); };
struct CMade2 { CTree mp_Tree; DMibReturnsPart() CNode *h1() { return mp_Tree.f_FindOr([&]() -> CNode * { return new CNode; }); } }; // C
// A pointer parameter that is kept, reached through a closure: as written directly.
struct CKeepStr { char const *m_s; void f_Set(DMibKeepsArgument char const *_p); }; inline char const *g_s; struct CKeepRef { int const &m_r; CKeepRef(DMibKeepsArgument int const &_r) : m_r(_r) {} };
void k1(char const *_p) { auto l = [&]() mutable -> char const ** { return &_p; }; g_s = *l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void k2(char const *_p, CKeepStr &_K) { auto l = [&]() mutable -> char const ** { return &_p; }; auto m = [&]() -> decltype(auto) { return l(); }; _K.f_Set(*m()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:157: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void k3(char const *_p) { auto l = [&, c = &_p]() mutable { g_s = *c; }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates {{.*}}
void k4() { int L = 0; auto l = [&](auto &_n) { static CKeepRef s_r(_n); (void)s_r; }; l(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// A view of a container kept in an element of another, in either order: as written directly, the end of neither reads it (7.5.4a).
struct CElem { CElem *m_pParent; }; struct CElemMap { CElemMap(); ~CElemMap(); DMibReturnsPart() CElem &operator [] (int _i); CElem **m_p; };
void m1() { CElemMap Builds; CElemMap Rules; auto l = [&] { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l(); } // C
void m2() { CElemMap Rules; CElemMap Builds; auto l = [&] { Builds[0].m_pParent = &Rules[0]; }; l(); } // C
void m3() { CElemMap Rules; CElemMap Builds; fg_In([&] { Builds[0].m_pParent = &Rules[0]; }); } // C
// A closure of the maker that a lowered closure calls: its own variables are of that run.
int fg_Read(CD const *_p); struct CReg { template <typename F> void f_ForEach(DMibRunsGivenFunctionInPlace F &&_f) const { while (g_b) _f(g_D); } template <typename F> void f_Done(DMibRunsGivenFunctionToCompletion F &&_f) const { _f(g_D); } }; inline CReg g_Reg;
void n1() { auto f = [](CD const &_r) { auto *p = &_r; return p->m_V; }; g_Reg.f_ForEach([&](CD const &_r) { g_n += f(_r); }); } // C
void n2() { auto f = [](CD const &_r) { auto *p = &_r; return p->m_V; }; g_Reg.f_Done([&](CD const &_r) { g_n += f(_r); }); } // C
void n3() { auto f = [](CD const &_r) { auto *p = &_r; return p->m_V; }; std::invoke([&](CD const &_r) { g_n += f(_r); }, CD()); } // C
void n4() { auto f = [](CD const &_r) { auto *p = &_r; return p->m_V; }; auto g = [&](CD const &_r) { return f(_r); }; g_Reg.f_ForEach([&](CD const &_r) { g_n += g(_r); }); } // C
void n5() { auto f = [](CD const *_p) { auto *p = _p; return fg_Read(p); }; g_Reg.f_ForEach([&](CD const &_r) { g_n += f(&_r); }); } // C
void n6() { CD const *p = nullptr; auto f = [&](CD const &_r) { p = &_r; }; g_Reg.f_ForEach([&](CD const &_r) { f(_r); }); g_n = fg_Read(p); } // W kept beyond the run
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
// An init capture is the closure object's: it holds what a run gave it when the next one reads it.
void p1() { auto l = [q = (int const *)nullptr](int a) mutable { if (q) g_n = *q; q = &a; }; l(1); l(2); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'a' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'a'{{.*}}
// A capture that is a member of a closure held by a function object, which isn't followed: judged in the closure's root.
void p2() { int L[2] = {}; TCFunction<void ()> f = [L] { g_p = L; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// What a call gives of a view given by value is what the view refers to.
struct CView { char const *m_p; int m_n; }; char const *fg_Ptr(DMibReturnsPart() CView _v);
void p3(CView _v) { CView v = _v; char const *p = fg_Ptr(v); g_c = *p; } // C (known false, the temporaries' rule: a part of a parameter by value)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which c{{.*}}
// Written directly these are missed: a closure keeps its report (R169).
struct CQ : CActor {
	DMibActorEntries(Destroy) CMap mp_M; TCSharedPointer<CState> mp_pS; CMap mp_L; DMibActorEntryCleared(mp_L) CE *mp_p = nullptr; struct CSt *m_pAny;
	void q1(CMap const &_r) { auto l = [&] { const_cast<CMap &>(_r).f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rul{{.*}}
	void q2() { auto &S = *mp_pS; auto l = [&](CMap &_r) { _r.f_Clear(); }; l(S.m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	void q3() { auto &S = *mp_pS; auto l = [&] { S.m_Items.f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	void q4(CSt *_p) { auto l = [&] { m_pAny = _p; }; l(); } // C (clean: as written directly)
	void q5() { auto *e = mp_L.f_FindEqual(1); if (e == mp_p) mp_p = nullptr; e = mp_L.f_FindEqual(2); mp_L.f_Remove(e); } // W written directly: the entry isn't the one that was compared
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryClea{{.*}}
	void q6() { auto *e = mp_L.f_FindEqual(1); if (e == mp_p) mp_p = nullptr; mp_L.f_Remove(e); } // C
};
// A pointer given back to the place it was read out of holds nothing new.
struct CPos { int m_n; }; struct CHelp { CPos const *&m_pPos; void f_Do(); };
void r1(CPos const *o_p) { CHelp H{o_p}; auto l = [&H] { auto pSaved = H.m_pPos; H.f_Do(); H.m_pPos = pSaved; }; l(); } // C
void r2(CPos const *o_p) { CHelp H{o_p}; auto pSaved = H.m_pPos; H.f_Do(); H.m_pPos = pSaved; } // C
// What holds a closure and nothing else is a closed list of function types: another class with a call operator can keep it (R180 (a)).
struct CReg2 { CReg2(TCFunction<void ()> _f); void operator () () const; };
void s1() { int L = 0; auto l = [&] { g_n = L; }; CReg2 r(l); r(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void s2() { int L = 0; TCFunction<void ()> f = [&] { g_n = L; }; f(); } // C
// What a runner lends ends on the way of an exception too (R180 (b)).
void t1() { CD const *p = nullptr; try { fg_In1([&](int const &_r) { static CD s; p = &s; }); } catch (...) { if (p) g_n = p->m_V; } } // C
void t2() { int const *p = nullptr; try { fg_In1([&](int const &_r) { p = &_r; fg_Do(); p = nullptr; }); } catch (...) { if (p) g_n = *p; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
void t3() { int const *p = nullptr; fg_In1([&](int const &_r) { p = &_r; try { fg_Do(); } catch (...) { } p = nullptr; }); if (p) g_n = *p; } // C
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designate{{.*}}
// A result is judged where it is returned, by whatever name (R180 (c)).
void u1() { auto l = [&]() -> int const * { int X = 1; int const &r = X; return &r; }; int const *p = l(); g_n = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'X' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void u2() { auto l = [&](int a) -> int const * { int const &r = a; return &r; }; g_n = *l(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'a' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
// An init capture that keeps what a run is given.
void v1() { auto k = [q = (int const *)nullptr](int const *a) mutable { if (q) g_n = *q; q = a; }; { int L = 0; k(&L); } k(nullptr); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'L' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'L'{{.*}}
void v2() { int L = 0; auto k = [q = (int const *)nullptr](int const *a) mutable { if (q) g_n = *q; q = a; }; k(&L); k(nullptr); } // C
// The same text can name another object: identity is by place (R180 (e)).
struct CHeld { int const *m_p; };
void w1() { CHeld Out{}; { int L = 0; CHeld In{&L}; CHeld *q = &In; int const *s = q->m_p; q = &Out; q->m_p = s; } g_n = *Out.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'L' ends with its scope, but what refers to it is kept here in 'Out', which is declared in a scope enclosing '{{.*}}

// The closure's own root is asked beside the lowered form (R180 (d)): what the direct form isn't judged completely of keeps its report.
struct CDtor { CD const *m_p = nullptr; ~CDtor(); };
struct CWrapsClosure { template <typename F> CWrapsClosure(F &&_f) {} void operator () () const; };
struct CDeclaredHolder { template <typename F> CDeclaredHolder(DMibKeepsArgument F &&_f) {} void operator () () const; };
CD fg_MkD(); int const *fg_PartOf(DMibReturnsPart() CD const &_d); struct CHoldsN { int const *m_p; }; int const *fg_PlainOf(CHoldsN const &_h); template <typename F> void fg_Many(DMibRunsGivenFunctionInPlace F &&_f) { for (int i = 0; i < g_n; ++i) _f(); } inline CD const *g_pc;
void x1() { CD L; CDtor v; v.m_p = &L; auto l = [&] { return v.m_p; }; g_pc = l(); } // W a member the solve doesn't follow, by reference
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'v' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void x2() { CD L; CDtor v; v.m_p = &L; auto l = [v] { return v.m_p; }; g_pc = l(); } // W by copy
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'l' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void x3() { CD L; CD const *p = nullptr; auto &r = p; r = &L; auto l = [&] { return p; }; g_pc = l(); } // W changed by another name
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void x4() { CD L; CHoldsN h; h.m_p = &L.m_V; auto l = [&] { return fg_PlainOf(h); }; g_p = l(); } // W what an argument holds
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'h' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void x5() { auto l = [&]() -> int const * { return fg_PartOf(fg_MkD()); }; g_p = l(); } // W a part of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it on{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only in what ends no late{{.*}}
void x6() { CD const &d = fg_MkD(); auto l = [&] { return &d.m_V; }; g_p = l(); } // W of one that a reference extends
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: the temporary 'd' is bound to ends with 'd', but a view of it is kept here (stored where it can be read after that); keep it only in what ends no later, or give what is k{{.*}}
void x7() { int L = 0; auto l = [&] { g_n = L; }; TCFunction<void ()> f = CWrapsClosure(l); f(); } // W made of a class that can keep it anywhere
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void x8() { int L = 0; CDeclaredHolder f = [&] { g_n = L; }; f(); } // C a class declared to keep it in the object
void x9() { fg_Many([q = (int const *)nullptr]() mutable { if (q) g_n = *q; int X = 1; q = &X; }); } // W a closure without a name is made once
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'X' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'X'{{.*}}
