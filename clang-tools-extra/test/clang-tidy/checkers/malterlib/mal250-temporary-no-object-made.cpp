// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What a temporary view gives of a value (7.5.1, R224; mal250-temporary-no-object), the reviewer's forms: a class with a constructor. A row stays wherever
// it isn't told that all the view was made of lives on; what is put in an aggregate's members isn't told as what it was made of.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
inline int g_n;
namespace NMib::NStr { struct CStrTraits_CStr { }; template <typename t_CTraits> struct TCStr { TCStr(); TCStr(TCStr const &); ~TCStr(); bool f_IsEmpty() const; char *m_pData; }; }
using CText = NMib::NStr::TCStr<NMib::NStr::CStrTraits_CStr>; void fg_Use(CText const &); inline CText const *g_pText; inline CText g_Text; bool fg_B();
// The YAML generator's form
struct CValue; template <typename t_CValueBase> struct TCYamlConstView { explicit TCYamlConstView(t_CValueBase const &_Value); CText const &f_LeadingComment() const; private: t_CValueBase const &mp_Value; };
struct CValue { CValue(); CValue(CValue const &); ~CValue(); TCYamlConstView<CValue> f_Yaml() const; CText m_Comment; }; CValue fg_MkValue(); inline CValue g_Value; TCYamlConstView<CValue> fg_AnyView(); CValue const &fg_AnyValue();
template <typename tf_CYamlView> CText const &fg_LeadingComment(DMibReturnsPart() tf_CYamlView const &_Yaml);
struct CVw { CValue const &m_p; int m_n; DMibReturnsPart() CText const &f_T() const; DMibReturnsPart() CText const *f_Tp() const; }; struct CVw2 { CValue const &m_p; CValue const &m_q; DMibReturnsPart() CText const &f_T() const; }; CVw fg_Vw(CValue const &_v); CVw fg_VwP(CValue const *_p); CVw fg_VwD(CValue const &_v, CValue const &_d = CValue()); CVw2 fg_Vw2(CValue const &_v, CValue const &_d = CValue()); CVw fg_VwR(DMibReturnsPart() CValue const &_v); CVw2 fg_Vw2R(DMibReturnsPart() CValue const &_v, DMibReturnsPart() CValue const &_d = CValue()); CVw fg_VwNone(); CVw fg_VwN(int _n); extern CValue *g_pV; extern CValue **g_ppV; CValue *fg_Find(); extern CVw (*g_pfVw)(CValue const &); struct CMk { CVw f_Vw(CValue const &_v) const; CVw operator () (CValue const &_v) const; CVw f_Own() const; CValue const *m_p; CValue m_V; }; inline CMk g_Mk; CMk fg_Mk(); struct CVwC { CValue const &m_r; int m_n; CVwC(CValue const &_v, int _n = 1); CVwC(CValue const &_v, CValue const &_d); DMibReturnsPart() CText const &f_T() const; }; struct CVwDef { CValue const &m_p; CVwDef(CValue const &_v = CValue()); DMibReturnsPart() CText const &f_T() const; }; struct CVwInit { CValue const &m_r; CValue const *m_q = &g_Value; DMibReturnsPart() CText const &f_T() const; }; struct CVwInitT { CValue const &m_r = CValue(); int m_n; DMibReturnsPart() CText const &f_T() const; }; struct CHoldVw { CValue const *m_p; }; CVw fg_VwH(CHoldVw _h); template <typename T> struct TUqV { T *m_p; TUqV(); TUqV(TUqV &&); ~TUqV(); DMibReturnsPart() T *operator -> () const; DMibReturnsPart() T &operator * () const; }; struct CTextB : CText { }; struct CVwB { CValue const &m_p; DMibReturnsPart() CTextB const &f_T() const; }; CVwB fg_VwB(CValue const &_v); struct CBf { CValue const &m_p; unsigned m_a : 3; char m_c; short m_s; DMibReturnsPart() CText const &f_T() const; }; CBf fg_Bf(CValue const &_v); struct CUni { union { CValue const *m_p; int m_n; }; DMibReturnsPart() CText const &f_T() const; }; CUni fg_Uni(CValue const &_v); struct CUniN { union { CValue const *m_p; __UINTPTR_TYPE__ m_n; }; DMibReturnsPart() CText const &f_T() const; }; CUniN fg_UniN(CValue const &_v); struct CLm { DMibReturnsPart() CText const &f_T() const; CValue const &m_p; decltype([] { }) m_f; }; CLm fg_Lm(CValue const &_v); struct CInB { CText const &m_r; DMibReturnsPart() CText const &f_T() const; }; struct CMpt { CText CValue::*m_pm; CValue const *m_p; DMibReturnsPart() CText const &f_T() const; }; CMpt fg_Mpt(CValue const &_v); struct CTd { CValue const *m_p; CTd(CTd const &); CTd(CValue const &); DMibReturnsPart() CText const &f_T() const; }; struct CEmpt { DMibReturnsPart() CText const &f_T() const; }; CEmpt fg_Empt(CValue const &_v); void fg_Chg(CValue &_v);
// CHECK-MESSAGES: :[[@LINE-1]]:1918: warning: 'm_p' holds a pointer to const in a union with 'm_n', through which it is read back without const; take the union apart, or give both members the same{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:2050: warning: 'm_p' holds a pointer to const in a union with 'm_n', through which it is read back without const; take the union apart, or give both members the same{{.*}}
extern bool g_b;
struct CEx { explicit CEx(CValue const &_v); DMibReturnsPart() CText const &f_T() const; DMibReturnsPart() CText const *f_Tp() const; private: CValue const &m_r; int m_n; }; struct CEx2 { CEx2(CValue const &_v, CValue const &_d); DMibReturnsPart() CText const &f_T() const; private: CValue const &m_r; CValue const &m_q; }; CEx fx(CValue const &_v); CEx fxD(CValue const &_v, CValue const &_d = CValue()); CEx fxN(); CEx fxI(int _n); CEx fxP(CValue const *_p); CEx fxH(CHoldVw _h); CEx fxHC(CHoldVw const &_h); CEx fxE(CEx const &_e); CEx fxS(TUqV<CValue> const &_u); extern CEx (*g_pfx)(CValue const &); struct CMx { CEx f_Vw(CValue const &_v) const; CEx f_Own() const; CEx f_Def(CValue const &_d = CValue()) const; CValue m_V; CValue const *m_p; }; inline CMx g_Mx; CMx fg_Mx(); inline CEx g_Ex(g_Value); CEx fxTh(CValue const &_v, CValue const *_p = nullptr); CEx fxT2(CValue const &_v, CText const &_t); CEx fxFn(CValue const &_v, CValue const &(*_pf)()); struct CSh { CValue *m_p; CSh(); CSh(CSh const &); ~CSh(); DMibReturnsPart() CValue &operator * () const; }; CSh fg_Sh(); struct CConvV { operator CValue const & () const; CValue m_V; }; CConvV fg_ConvV(); CEx const &fxRef(CValue const &_v);

void n01(CValue const &_v, CValue const *_p) { CText const &r = fx(_v).f_T(); fg_Use(r); } // C
void n02(CValue const &_v, CValue const *_p) { CText const &r = fxD(_v).f_T(); fg_Use(r); } // W a default argument is a temporary value
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n03(CValue const &_v, CValue const *_p) { CText const &r = fxD(_v, _v).f_T(); fg_Use(r); } // C
void n04(CValue const &_v, CValue const *_p) { CText const &r = fxD(_v, CValue()).f_T(); fg_Use(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n05(CValue const &_v, CValue const *_p) { CText const &r = fxN().f_T(); fg_Use(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n06(CValue const &_v, CValue const *_p) { CText const &r = fxI(1).f_T(); fg_Use(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n07(CValue const &_v, CValue const *_p) { CText const &r = fxP(_p).f_T(); fg_Use(r); } // W (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n08(CValue const &_v, CValue const *_p) { CText const &r = fxP(fg_Find()).f_T(); fg_Use(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n09(CValue const &_v, CValue const *_p) { CText const &r = fxP(g_pV).f_T(); fg_Use(r); } // C
void n10(CValue const &_v, CValue const *_p) { CText const &r = fxP(nullptr).f_T(); fg_Use(r); } // C
void n11(CValue const &_v, CValue const *_p) { CText const &r = fx(*fg_Find()).f_T(); fg_Use(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n12(CValue const &_v, CValue const *_p) { CText const &r = fx(fg_AnyValue()).f_T(); fg_Use(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n13(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; p = fxH(CHoldVw{&y}).f_Tp(); } fg_Use(*p); } // W by a holder that ended
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n14(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; CHoldVw h{&y}; p = fxHC(h).f_Tp(); } fg_Use(*p); } // W by a named holder
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n15(CValue const &_v, CValue const *_p) { CHoldVw h{nullptr}; CText const *p; { CValue y; h.m_p = &y; p = fxHC(h).f_Tp(); } fg_Use(*p); } // W by a holder that lives, of what ended
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'y' ends with its scope, but what refers to it is kept here in 'h', which is declared in a scope enclosing 'y''s and can be read after 'y' ends; keep {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:112: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n16(CValue const &_v, CValue const *_p) { CHoldVw h{fg_Find()}; CText const &r = fxHC(h).f_T(); fg_Use(r); } // W by a holder of what is untold
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n17(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; p = fxE(fx(y)).f_Tp(); } fg_Use(*p); } // W a chain of what ended
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n18(CValue const &_v, CValue const *_p) { CText const &r = fxE(fx(CValue())).f_T(); fg_Use(r); } // W a chain of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n19(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; CEx e(y); p = fxE(e).f_Tp(); } fg_Use(*p); } // W by a named view
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n20(CValue const &_v, CValue const *_p) { CEx e = fx(CValue()); CText const &r = fxE(e).f_T(); fg_Use(r); } // W by a named view of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n21(CValue const &_v, CValue const *_p) { CEx e(fg_AnyValue()); CText const &r = fxE(e).f_T(); fg_Use(r); } // W by a named view, untold
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n22(CValue const &_v, CValue const *_p) { CText const *p; { TUqV<CValue> u; p = fxS(u).f_Tp(); } fg_Use(*p); } // W an owner that ended
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n23(CValue const &_v, CValue const *_p) { TUqV<CValue> u; CText const &r = fxS(u).f_T(); u.~TUqV(); fg_Use(r); } // W an owner given another (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n24(CValue const &_v, CValue const *_p) { CText const *p; { TUqV<CValue> u; p = fx(*u).f_Tp(); } fg_Use(*p); } // W its object
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n25(CValue const &_v, CValue const *_p) { CText const &r = fx(*fg_Sh()).f_T(); fg_Use(r); } // W a temporary owner
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n26(CValue const &_v, CValue const *_p) { CText const &r = g_pfx(_v).f_T(); fg_Use(r); } // C
void n27(CValue const &_v, CValue const *_p) { CText const &r = g_Mx.f_Vw(_v).f_T(); fg_Use(r); } // C
void n28(CValue const &_v, CValue const *_p) { CText const &r = fg_Mx().f_Own().f_T(); fg_Use(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n29(CValue const &_v, CValue const *_p) { CText const &r = g_Mx.f_Def().f_T(); fg_Use(r); } // W a default
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n30(CValue const &_v, CValue const *_p) { CText const &r = fxTh(_v).f_T(); fg_Use(r); } // C a null default
void n31(CValue const &_v, CValue const *_p) { CText const &r = fxT2(_v, CText()).f_T(); fg_Use(r); } // W a temporary string beside
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n32(CValue const &_v, CValue const *_p) { CText const &r = CEx2(_v, CValue()).f_T(); fg_Use(r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n33(CValue const &_v, CValue const *_p) { CText const &r = CEx(g_b ? _v : fg_AnyValue()).f_T(); fg_Use(r); } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n34(CValue const &_v, CValue const *_p) { CText const &r = fx(fg_ConvV()).f_T(); fg_Use(r); } // W converted from a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n35(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; auto l = [&] { return fx(y); }; p = l().f_Tp(); } fg_Use(*p); } // W by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n36(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; p = [&] { return CEx(y); }().f_Tp(); } fg_Use(*p); } // W by a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n37(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; auto l = [v = CEx(y)] { return v; }; p = l().f_Tp(); } fg_Use(*p); } // W by a capture
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n38(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; p = (g_b ? fx(y) : fx(_v)).f_Tp(); } fg_Use(*p); } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n39(CValue const &_v, CValue const *_p) { CText const *p; { CValue a[2]; p = fx(a[1]).f_Tp(); } fg_Use(*p); } // W an element that ended
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n40(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; CValue const *q = &y; p = fxP(q).f_Tp(); } fg_Use(*p); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n41(CValue const &_v, CValue const *_p) { CValue const *q = nullptr; CText const *p; { CValue y; q = &y; p = fxP(q).f_Tp(); } fg_Use(*p); } // W by a pointer that lives
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'y' ends with its scope, but what refers to it is kept here in 'q', which is declared in a scope enclosing 'y''s and can be read after 'y' ends; keep {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:115: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n42(CValue const &_v, CValue const *_p) { CText const &r = fxFn(_v, nullptr).f_T(); fg_Use(r); } // C
void n43(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; p = fg_Uni(y).f_T().f_IsEmpty() ? nullptr : &fg_Uni(y).f_T(); } fg_Use(*p); } // W a union
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n44(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; p = CEx(fx(y)).f_Tp(); } fg_Use(*p); } // W a copy
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n45(CValue const &_v, CValue const *_p) { CText const *p = nullptr; { CValue y; try { p = fx(y).f_Tp(); } catch (...) { } } fg_Use(*p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n46(CValue const &_v, CValue const *_p) { CText const *p; for (int i = 0; i < 2; ++i) { CValue y; if (i) fg_Use(*p); p = fx(y).f_Tp(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
