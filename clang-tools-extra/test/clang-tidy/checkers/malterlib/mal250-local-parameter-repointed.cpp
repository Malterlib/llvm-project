// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// A phase function's pointer parameter is the caller's object (5.3.4) only until something can have pointed it elsewhere: by its name or another
// name of it, in the order of the flow; what the language doesn't sequence can run in either order (R178). W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; CState *m_pRaw; };
CState *fg_State();
void fg_Re(CState *&_p);
void fg_Look(CState *const &_p);
CState *const *fg_Same(CState *const *_pp);
struct CKeep { CState *const *m_p; CKeep(CState *const *_p); void f_Set(CState *const *_p); };
struct CKeepRef { CState *const &m_r; CKeepRef(CState *const &_r); };
struct CNumber { int m_n; CNumber(CState *const &_r); };
CKeep fg_Made(CState *const *_p);
void fg_Fill(CKeep &o_k, CState *const *_p);
void fg_LookP(CState *const *_p);
int fg_Count(CState *const &_p);
struct CLeads { CKeep *m_pTo; void f_SetConst(CState *const *_p) const; };
struct CBytes { alignas(8) char m_b[8]; CBytes(CState *const *_p); CState *const *f_Get(); };
struct CMutable { mutable CKeep m_Keep{nullptr}; };
void fg_ToConst(CKeep *const &_p, CState *const *_pp);
void fg_ToConst2(CKeep *const *_p, CState *const *_pp);
void fg_ToConst3(CLeads const &_l, CState *const *_pp);
void fg_ByValue(CLeads _l, CState *const *_pp);
void fg_ToMutable(CMutable const &_m, CState *const *_pp);
void fg_ToVoid(void *_o, CState *const *_pp);
void fg_ToNumber(unsigned long &o_n, CState *const *_pp);
unsigned long fg_AsNumber(CState *const *_pp);
void fg_ToBytes(char (&o_b)[8], CState *const *_pp);
void fg_LookAt(CState *const &_p, char const *_pText, int _n, bool &o_b);
void fg_LookVoid(void const *_p);
template <int t_Depth> struct CDeep { CDeep<t_Depth - 1> m_a; CDeep<t_Depth - 1> m_b; };
template <> struct CDeep<0> { char m_n; };
extern CDeep<30> g_Deep;
void fg_FillDeep(CDeep<30> &o_d, CState *const &_p);
extern bool g_b;
extern void const *g_pv;
int fg_Two(int, int);
void fg_May();
#define PH DMibActorPhase(Destroy) void
#define L auto l = [&](CMap &m) { m.f_Clear(); return 1; }
struct CApp : CPhaseActor
{
	TCFunction<void ()> mp_f;
	PH d_1(CState *_p) { _p->m_Items.f_Clear(); } // C the direct form
	PH d_2(CState *_p) { _p = fg_State(); _p->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_1(CState *_p) { _p = fg_State(); L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_2(CState *&_p) { _p = fg_State(); L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_3(CState *_p) { _p = _p->m_pRaw; L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_4(CState *_p) { _p = fg_State(); auto l = [&] { _p->m_Items.f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_5(CState *_p) { _p = fg_State(); auto &r = _p->m_Items; auto l = [&] { r.f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_6(CState *_p) { _p = fg_State(); auto *q = &_p->m_Items; auto l = [&] { q->f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_7(CState *_p) { _p = fg_State(); auto l = [&]() -> CMap & { return _p->m_Items; }; l().f_Clear(); } // W given back
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_8(CState *_p) { _p = fg_State(); auto l = [q = &_p->m_Items] { q->f_Clear(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_9(CState *_p) { auto s = [&] { _p = fg_State(); }; s(); L; l(_p->m_Items); } // W by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_10(CState *_p) { fg_Re(_p); L; l(_p->m_Items); } // W given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_11(CState *_p) { CState *&r = _p; r = fg_State(); L; l(_p->m_Items); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_12(CState *_p) { ++_p; L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_13(CState *_p) { if (g_b) _p = fg_State(); auto l = [&] { auto &r = _p->m_Items; r.f_Clear(); }; l(); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_14(CState *_p) { _p = fg_State(); CMap *q = nullptr; auto s = [&] { q = &_p->m_Items; }; s(); q->f_Clear(); } // W left by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_15(CState *_p) { L; l(_p->m_Items); _p = fg_State(); l(_p->m_Items); } // W the second call
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_16(CState *_p) { L; for (int i = 0; i < 2; ++i) { l(_p->m_Items); _p = fg_State(); } } // W the next round
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_17(CState *_p) { CState **pp = &_p; *pp = fg_State(); L; l(_p->m_Items); } // W by its address
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_18(CState *_p) { CState *const *pp = &_p; *const_cast<CState **>(pp) = fg_State(); L; l(_p->m_Items); } // W the const cast away
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_19(CState *_p) { CState *const *pp = &_p; *const_cast<CState **>(fg_Same(pp)) = fg_State(); L; l(_p->m_Items); } // W given back
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_20(CState *_p) { void const *pv = &_p; *(CState **)pv = fg_State(); L; l(_p->m_Items); } // W by a pointer to void
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_21(CState *_p) { CState *const *pp = &_p; void const *pv = pp; *(CState **)pv = fg_State(); L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_22(CState *_p) { CState *const *pp = &_p; g_pv = ({ pp; }); fg_May(); L; l(_p->m_Items); } // W left by a statement expression
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_23(CState *_p) { L; fg_Two(l(_p->m_Items), (_p = fg_State(), 1)); } // W the arguments run in either order
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_24(CState *_p) { L; int n = l(_p->m_Items) + (_p = fg_State(), 1); (void)n; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_25(CState *_p) { L; int a[4]{}; a[l(_p->m_Items)] += (_p = fg_State(), 1); } // W the right side first
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH c_26(CState *_p) { L; try { _p = fg_State(); fg_May(); } catch (...) { l(_p->m_Items); } } // W in a handler
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k_1(CState *_p) { CKeep k(&_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W kept by a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k_2(CState *_p) { CKeepRef k(_p); const_cast<CState *&>(k.m_r) = fg_State(); L; l(_p->m_Items); } // W by a reference member
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k_3(CState *_p) { CKeep k = fg_Made(&_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W in what a call gives back
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k_4(CState *_p) { CKeep k(nullptr); fg_Fill(k, &_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W in what it is given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k_5(CState *_p) { CKeep k(nullptr); k.f_Set(&_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W in what it is called on
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k_6(CState *_p) { *const_cast<CState **>(CKeep(&_p).m_p) = fg_State(); L; l(_p->m_Items); } // W at once
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH k_7(CState *_p) { fg_LookP(&_p); L; l(_p->m_Items); } // C nothing is given back
	PH k_8(CState *_p) { fg_FillDeep(g_Deep, _p); L; l(_p->m_Items); } // W numbers enough to hold it; each class asked once
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_1(CState *_p) { CKeep k(nullptr); CKeep *h = &k; fg_ToConst(h, &_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W a pointer to a holder, to const
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_2(CState *_p) { CKeep k(nullptr); CKeep *h = &k; fg_ToConst2(&h, &_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W one more pointer
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_3(CState *_p) { CKeep k(nullptr); CLeads h{&k}; fg_ToConst3(h, &_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W what leads to a holder, to const
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_4(CState *_p) { CKeep k(nullptr); CLeads h{&k}; fg_ByValue(h, &_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_5(CState *_p) { CKeep k(nullptr); CLeads h{&k}; h.f_SetConst(&_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W a const function of it
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_6(CState *_p) { CMutable m; fg_ToMutable(m, &_p); *const_cast<CState **>(m.m_Keep.m_p) = fg_State(); L; l(_p->m_Items); } // W a mutable member
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_7(CState *_p) { CKeep k(nullptr); fg_ToVoid(&k, &_p); *const_cast<CState **>(k.m_p) = fg_State(); L; l(_p->m_Items); } // W as void
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_8(CState *_p) { CBytes k(&_p); *const_cast<CState **>(k.f_Get()) = fg_State(); L; l(_p->m_Items); } // W in bytes
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_9(CState *_p) { unsigned long n = 0; fg_ToNumber(n, &_p); *(CState **)n = fg_State(); L; l(_p->m_Items); } // W as a number
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_10(CState *_p) { auto n = fg_AsNumber(&_p); *(CState **)n = fg_State(); L; l(_p->m_Items); } // W given back as one
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_11(CState *_p) { alignas(8) char b[8]; fg_ToBytes(b, &_p); **(CState ***)b = fg_State(); L; l(_p->m_Items); } // W in bytes given
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_12(CState *_p) { bool b = false; fg_LookAt(_p, "x", 3, b); fg_LookVoid(&_p); if (_p == fg_State()) return; L; l(_p->m_Items); } // C nothing there holds one
	PH g_13(CState *_p) { int n = sizeof(_p = fg_State()) + noexcept(_p = fg_State()); (void)n; L; l(_p->m_Items); } // C not evaluated
	PH g_14(CState *_p) { auto s = [&] { _p = fg_State(); }; L; l(_p->m_Items); s(); } // C the closure runs after (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH g_15(CState *_p) { auto s = [&] { _p = fg_State(); }; s(); L; l(_p->m_Items); } // W and before
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH g_16(CState *_p) { L; auto k = [&] { l(_p->m_Items); }; k(); mp_f = k; _p = fg_State(); } // W the closure also runs later
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'operator()', whose parameter 'm', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	// A closure called where it is written has run before what is around the call.
	PH i_1(CState *_p) { L; int a[4]{}; a[l(_p->m_Items)] = [&] { _p = fg_State(); return 1; }(); } // W the right side first
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i_2(CState *_p) { L; fg_Two(l(_p->m_Items), [&] { _p = fg_State(); return 1; }()); } // W either order
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i_3(CState *_p) { L; int a[4]{}; a[l(_p->m_Items)] = [](CState *&r) { r = fg_State(); return 1; }(_p); } // W given to it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH i_4(CState *_p) { L; l(_p->m_Items); [&] { _p = fg_State(); }(); } // C after (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH i_5(CState *_p) { L; auto s = [&] { _p = fg_State(); return 1; }; int a[4]{}; a[l(_p->m_Items)] = s(); } // W by its name
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// A block.
	PH h_1(CState *_p) { CState *&r = _p; auto b = ^{ r = fg_State(); }; b(); L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH h_2(CState *_p) { CState **pp = &_p; ^{ *pp = fg_State(); }(); L; l(_p->m_Items); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH h_3(CState *_p) { __block CState *p = _p; ^{ p = fg_State(); }(); L; l(_p->m_Items); (void)p; } // C a copy of it
	PH h_4(CState *_p) { ^{ (void)_p->m_pRaw; }(); L; l(_p->m_Items); } // C read
	PH e_1(CState *_p) { L; l(_p->m_Items); } // C
	PH e_2(CState *_p) { L; l(_p->m_Items); _p = fg_State(); } // C after (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH e_3(CState *_p) { L; if (g_b) { _p = fg_State(); return; } l(_p->m_Items); } // C on another way (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH e_4(CState *_p) { CState *&r = _p; if (!r || r == fg_State()) return; L; l(_p->m_Items); } // C only read
	PH e_5(CState *_p) { CState *const *pp = &_p; fg_Look(*pp); L; l(_p->m_Items); } // C given to const
	PH e_6(CState *_p) { auto s = [&] { return _p->m_pRaw; }; if (s()) return; L; l(_p->m_Items); } // C a closure that reads
	PH e_7(CState *_p) { L; int n = l(_p->m_Items) && (_p = fg_State(), true); (void)n; } // C in order (reported as written directly, as on the pushed head)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without{{.*}}
	PH e_8(CState *_p) { auto l = [&] { _p->m_Items.f_Clear(); }; l(); _p = fg_State(); } // W a pointer captured itself is judged in the closure, whenever it is changed
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	PH e_9(CState &_s) { _s.m_pRaw = nullptr; L; l(_s.m_Items); } // C an object by reference
	PH e_10(CState *_p) { _p->m_pRaw = nullptr; CState *q = _p; q = fg_State(); L; l(_p->m_Items); (void)q; } // C a copy of it pointed elsewhere
	PH e_11(CState *_p) { CMap *q = nullptr; auto s = [&] { q = &_p->m_Items; }; s(); q->f_Clear(); } // C
};
