// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=ALWAYS,ON %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++20-or-later -check-suffixes=ALWAYS %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibResultHoldsCopyOfArgument (DEFINITION-2 6.4.9a, 7.5.3c; R87 (a), R95 (b)): the result holds the VALUE of the
// argument, copied or moved, and nothing of the argument object. The caller judges what the argument holds by how long
// the result lives; the body is held to it: the argument itself is not in the result. The annotator's factories
// (CStdInReaderParams::fs_Create, CProcessLaunchParams::fs_Launch*, the owner of a launch) are d01, d02, d09 and their
// callers. cNN and dNN are right, wNN and eNN are defects.

#include "malterlib-actor-phase.h"
#define HOLDS DMibResultHoldsCopyOfArgument
namespace NF
{
	// A function object as the framework's: it keeps the value it is made of or assigned.
	template <typename t_CSignature> struct TCFunction;
	template <typename t_CReturn, typename ...tp_CParams> struct TCFunction<t_CReturn (tp_CParams...)>
	{
		TCFunction(); ~TCFunction();
		TCFunction(DMibKeepsCopyOfArgument TCFunction const &_Other); TCFunction(DMibKeepsCopyOfArgument TCFunction &&_Other);
		TCFunction &operator = (DMibKeepsCopyOfArgument TCFunction const &_Other); TCFunction &operator = (DMibKeepsCopyOfArgument TCFunction &&_Other);
		template <typename t_FFunction> TCFunction(DMibKeepsArgument t_FFunction &&_fFunction) { mp_pFunction = new auto(_fFunction); }
		t_CReturn operator () (tp_CParams...) const;
		void *mp_pFunction = nullptr;
	};
}
using FF = NF::TCFunction<void ()>;
struct CParams { FF m_f; int m_n = 0; };
struct CView { int const *m_p = nullptr; int const *m_q = nullptr; };
CParams fg_Copied(int _n, HOLDS FF const &_f);
CParams fg_Moved(HOLDS FF &&_f);
void *fg_Open(HOLDS CParams const &_Params);
CView fg_ViewOf(HOLDS CView const &_v, CView const &_Other);
CView fg_ViewByValue(HOLDS CView _v);
CView fg_ViewOfPointer(HOLDS CView const *_p);
CParams g_P; void *g_pv; CView g_v; int g_i; void fg_Look(CParams const &_P);
void fg_Static();
// The caller, clean
void c01() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); } // C
void c02() { int L = 0; auto P = fg_Moved([&] { ++L; }); P.m_f(); } // C
void c03() { g_P = fg_Copied(1, &fg_Static); g_P = fg_Moved(&fg_Static); } // C
void c04() { g_P = fg_Copied(1, [] { fg_Static(); }); } // C
CParams c05() { return fg_Copied(1, [] { fg_Static(); }); } // C
void c06() { FF f = [] { }; g_P = fg_Copied(1, f); } // C
CParams c07() { FF f = [] { }; return fg_Moved(NMib::fg_Move(f)); } // C
void c08() { CView V{&g_i, nullptr}; g_v = fg_ViewOf(V, V); } // C
void c09() { int L = 0; CView V{&L, nullptr}; auto W = fg_ViewOf(V, V); g_i = *W.m_p; } // C
void c10() { int L = 0; CView O{&L, nullptr}; CView V{&g_i, nullptr}; g_v = fg_ViewOf(V, O); } // C
void c11() { CParams P; P.m_f = &fg_Static; g_pv = fg_Open(P); } // C
void c12() { int L = 0; CParams P; P.m_f = [&] { ++L; }; void *p = fg_Open(P); (void)p; } // known, right but reported, as without the declaration (closure put into a part of a holder)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c13() { g_v = fg_ViewByValue(CView{&g_i, nullptr}); CView V{&g_i, nullptr}; g_v = fg_ViewOfPointer(&V); } // C
void c14() { int n = 0; fg_Copied(1, [n]() mutable { ++n; }); } // C
void c15(int n) { g_P = fg_Copied(n, [n] { g_i = n; }); } // C
// The caller: the result outlives what the argument holds
void w01() { int L = 0; g_P = fg_Copied(1, [&] { ++L; }); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w02() { int L = 0; static CParams s_P; s_P = fg_Copied(1, [&] { ++L; }); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CParams w03() { int L = 0; return fg_Moved([&] { ++L; }); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w04() { int L = 0; FF f = [&] { ++L; }; g_P = fg_Copied(1, f); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
CParams w05() { int L = 0; FF f = [&] { ++L; }; return fg_Moved(NMib::fg_Move(f)); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:65: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void w06() { int L = 0; CView V{&L, nullptr}; g_v = fg_ViewOf(V, V); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
CView w07() { int L = 0; CView V; V.m_q = &L; return fg_ViewOf(V, V); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w08() { int L = 0; CParams P; P.m_f = [&] { ++L; }; g_pv = fg_Open(P); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w09() { CParams O; { int L = 0; O = fg_Copied(1, [&] { ++L; }); } O.m_f(); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but what refers to it is kept here in 'O', which is declared in a scop{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w10() { int L = 0; g_v = fg_ViewByValue(CView{&L, nullptr}); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void w11() { int L = 0; CView V{&L, nullptr}; g_v = fg_ViewOfPointer(&V); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void w12() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); g_P = P; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void w13() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); g_P = NMib::fg_Move(P); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:68: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void w14() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); g_P.m_f = P.m_f; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w15() { int L = 0; int const *p = &L; g_v = fg_ViewOf(CView{p, nullptr}, g_v); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void w16() { int L = 0; CParams P; P.m_f = [&] { ++L; }; g_P.m_f = P.m_f; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w17() { int L = 0; FF f = [&] { ++L; }; auto P = fg_Copied(1, f); g_P.m_f = P.m_f; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w18() { int L = 0; g_P = fg_Moved(FF([&] { ++L; })); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
struct CMem { CParams m_P; void w19() { int L = 0; m_P = fg_Copied(1, [&] { ++L; }); } void c16() { m_P = fg_Copied(1, [this] { m_P.m_n = 1; }); } }; // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w20() { int L = 0; auto &&P = fg_Copied(1, [&] { ++L; }); g_P = P; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:70: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
void c17() { int L = 0; auto &&P = fg_Copied(1, [&] { ++L; }); P.m_f(); } // C
void c18() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); P.m_n = 3; auto Q = P; Q.m_f(); } // W: reported like any holder that is copied to a local (c23)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c19() { int L = 0; fg_Copied(1, [&] { ++L; }).m_f(); } // C
void c20() { FF f = &fg_Static; int L = 0; g_P = fg_Copied(1, f); f = [&] { ++L; }; } // W: given before it gets the closure, reported as without the declaration
// CHECK-MESSAGES-ON: :[[@LINE-1]]:72: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w21() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); fg_Look(P); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w22() { int L = 0; CParams P; P.m_f = [&] { ++L; }; fg_Look(P); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c23() { int L = 0; CParams P; P.m_f = [&] { ++L; }; auto Q = P; Q.m_f(); } // W: a holder filled directly, reported the same
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c24() { int L = 0; CParams P; P.m_f = [&] { ++L; }; CParams Q; Q = P; Q.m_f(); } // known, right but reported, as without the declaration (closure put into a part of a holder)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c25() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); CParams Q; Q = P; Q.m_f(); } // C
void c26() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); auto Q = NMib::fg_Move(P); Q.m_f(); } // W: reported like any holder that is moved to a local (c27)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c27() { int L = 0; CParams P; P.m_f = [&] { ++L; }; auto Q = NMib::fg_Move(P); Q.m_f(); } // W: a holder filled directly, reported the same
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void w26() { CParams Q; { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); Q.m_f = P.m_f; } Q.m_f(); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c28() { int L = 0; auto P = fg_Copied(1, [&] { ++L; }); CParams Q; Q.m_f = P.m_f; Q.m_f(); } // C
// The body
struct CHold { FF const *m_pf = nullptr; FF m_f; }; CParams const &fg_Same(DMibReturnsPart() CParams const &_P);
CParams d01(HOLDS FF const &_f) { CParams R; R.m_f = _f; return R; } // C
CParams d02(HOLDS FF &&_f) { CParams R; R.m_f = NMib::fg_Move(_f); return R; } // C
CParams d03(HOLDS FF const &_f) { return CParams{_f, 1}; } // C
CView d04(HOLDS CView const &_v) { return _v; } // C
CView d05(HOLDS CView const &_v) { CView R = _v; R.m_q = _v.m_p; return R; } // C
CView d06(HOLDS CView const *_p) { return *_p; } // C
CView d07(HOLDS CView _v) { return _v; } // C
void *d08(HOLDS CParams const &_P) { return new CParams(_P); } // C
CHold e01(HOLDS FF const &_f) { return CHold{&_f, {}}; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:46: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
CHold e02(HOLDS FF const &_f) { CHold R; R.m_pf = &_f; return R; } // not yet: MISSED, as of every class whose compiler-made copy copies a member with a written one
CHold e03(HOLDS FF &_f) { CHold R; R.m_pf = &_f; return R; } // not yet: MISSED, as e02
FF const *e04(HOLDS FF const &_f) { return &_f; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:44: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
CView e05(HOLDS int const &_n) { return CView{&_n, nullptr}; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:47: warning: '_n' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
CParams const &e06(HOLDS CParams const &_P) { return _P; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:54: warning: '_P' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), but what it desi{{.*}}
CView e07(HOLDS CView const &_v, int const &_n) { CView R = _v; R.m_q = &_n; return R; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:85: warning: '_n' is given by reference to const, which callers trust not to be kept beyond the call, but wh{{.*}}
CView e08(HOLDS CView const &_v) { int L = 0; CView R = _v; R.m_q = &L; return R; } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
namespace NF { template <typename t_C> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(DMibKeepsArgument TCUniquePointer &&); TCUniquePointer &operator = (DMibKeepsArgument TCUniquePointer &&); ~TCUniquePointer(); explicit TCUniquePointer(DMibKeepsArgument t_C *_p); t_C *operator -> () const; t_C *m_p; }; }
struct CKeeper { CKeeper(DMibKeepsCopyOfArgument CParams const &_p, int _Flag); ~CKeeper(); CParams m_P; };
NF::TCUniquePointer<CKeeper> d09(HOLDS CParams const &_p, int _Flag) { return NF::TCUniquePointer<CKeeper>(new CKeeper(_p, _Flag)); } // C
void c21() { int L = 0; CParams P; P.m_f = [&] { ++L; }; auto pK = d09(P, 1); } // known, right but reported, as without the declaration (closure put into a part of a holder)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
NF::TCUniquePointer<CKeeper> g_pK; void w23() { int L = 0; CParams P; P.m_f = [&] { ++L; }; g_pK = d09(P, 1); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
NF::TCUniquePointer<CKeeper> w24() { int L = 0; CParams P; P.m_f = [&] { ++L; }; return d09(P, 1); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
CParams d10(HOLDS FF const &_f, HOLDS FF const &_g, bool _b) { CParams R; R.m_f = _b ? _f : _g; return R; } // C
void w25() { int L = 0; g_P = d10(&fg_Static, [&] { ++L; }, true); } // W
// CHECK-MESSAGES-ON: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c22() { int L = 0; CParams P = d10(&fg_Static, [&] { ++L; }, true); P.m_f(); } // C

// The declaration itself: overrides, a lost declaration, misuses.
struct CLauncher
{
	virtual CParams f_Launch(DMibResultHoldsCopyOfArgument FF const &_f);
	virtual CParams f_Plain(FF const &_f);
	virtual CParams f_Same(DMibResultHoldsCopyOfArgument FF const &_f);
};
struct CLauncherDerived : CLauncher
{
	CParams f_Launch(FF const &_f) override; // W: without it
// CHECK-MESSAGES-ALWAYS: :[[@LINE-1]]:29: warning: '_f' of 'f_Launch' and the same parameter of 'f_Launch', which it overrides, aren't both declar{{.*}}
	CParams f_Plain(DMibResultHoldsCopyOfArgument FF const &_f) override; // W: callers through the base don't know it
// CHECK-MESSAGES-ALWAYS: :[[@LINE-1]]:58: warning: '_f' of 'f_Plain' and the same parameter of 'f_Plain', which it overrides, aren't both declared{{.*}}
	CParams f_Same(DMibResultHoldsCopyOfArgument FF const &_f) override; // C
};
CParams (*g_pfLost)(int, FF const &) = &fg_Copied; // W: lost
// CHECK-MESSAGES-ON: :[[@LINE-1]]:41: warning: 'fg_Copied' is declared DMibResultHoldsCopyOfArgument, which its callers rely on, but it is con{{.*}}
CParams (*g_pfKept)(int, DMibResultHoldsCopyOfArgument FF const &) = &fg_Copied; // C
void m01(DMibResultHoldsCopyOfArgument FF const &_f); // W: nothing is returned
// CHECK-MESSAGES-ALWAYS: :[[@LINE-1]]:50: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
int m02(DMibResultHoldsCopyOfArgument FF const &_f); // W: a number holds nothing
// CHECK-MESSAGES-ALWAYS: :[[@LINE-1]]:49: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a funct{{.*}}
TCFuture<int> m03(DMibResultHoldsCopyOfArgument FF _f) { co_return 1; } // W: a coroutine
// CHECK-MESSAGES-ALWAYS: :[[@LINE-1]]:52: warning: '_f' is declared to be copied into the result (DMibResultHoldsCopyOfArgument), which on a corou{{.*}}
struct CMisplaced { DMibResultHoldsCopyOfArgument int m_n; }; // W
// CHECK-MESSAGES-ALWAYS: :[[@LINE-1]]:55: warning: 'm_n' is declared with an annotation ('malterlib-result-holds-copy-of-argument') on a declarati{{.*}}
CParams m04(FF const &_f);
CParams m04(DMibResultHoldsCopyOfArgument FF const &_f); // W: only later
// CHECK-MESSAGES-ALWAYS: :[[@LINE-1]]:9: warning: 'm04' has a parameter declared to be copied into the result (DMibResultHoldsCopyOfArgument) her{{.*}}
template <typename tf_C> tf_C m05(DMibResultHoldsCopyOfArgument FF const &_f, tf_C _c) { return _c; } // C: of some instantiation
int m06() { return m05(FF(), 1); } // C
