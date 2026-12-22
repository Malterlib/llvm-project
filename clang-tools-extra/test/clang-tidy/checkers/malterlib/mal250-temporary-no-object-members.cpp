// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What a temporary view gives of a value (7.5.1, R224; mal250-temporary-no-object), the reviewer's forms: a class with pointers that is an aggregate. A row stays wherever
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
struct CVw { CValue const *m_p; int m_n; DMibReturnsPart() CText const &f_T() const; DMibReturnsPart() CText const *f_Tp() const; }; struct CVw2 { CValue const *m_p; CValue const *m_q; DMibReturnsPart() CText const &f_T() const; }; CVw fg_Vw(CValue const &_v); CVw fg_VwP(CValue const *_p); CVw fg_VwD(CValue const &_v, CValue const &_d = CValue()); CVw2 fg_Vw2(CValue const &_v, CValue const &_d = CValue()); CVw fg_VwR(DMibReturnsPart() CValue const &_v); CVw2 fg_Vw2R(DMibReturnsPart() CValue const &_v, DMibReturnsPart() CValue const &_d = CValue()); CVw fg_VwNone(); CVw fg_VwN(int _n); extern CValue *g_pV; extern CValue **g_ppV; CValue *fg_Find(); extern CVw (*g_pfVw)(CValue const &); struct CMk { CVw f_Vw(CValue const &_v) const; CVw operator () (CValue const &_v) const; CVw f_Own() const; CValue const *m_p; CValue m_V; }; inline CMk g_Mk; CMk fg_Mk(); struct CVwC { CValue const &m_r; int m_n; CVwC(CValue const &_v, int _n = 1); CVwC(CValue const &_v, CValue const &_d); DMibReturnsPart() CText const &f_T() const; }; struct CVwDef { CValue const *m_p; CVwDef(CValue const &_v = CValue()); DMibReturnsPart() CText const &f_T() const; }; struct CVwInit { CValue const &m_r; CValue const *m_q = &g_Value; DMibReturnsPart() CText const &f_T() const; }; struct CVwInitT { CValue const &m_r = CValue(); int m_n; DMibReturnsPart() CText const &f_T() const; }; struct CHoldVw { CValue const *m_p; }; CVw fg_VwH(CHoldVw _h); template <typename T> struct TUqV { T *m_p; TUqV(); TUqV(TUqV &&); ~TUqV(); DMibReturnsPart() T *operator -> () const; DMibReturnsPart() T &operator * () const; }; struct CTextB : CText { }; struct CVwB { CValue const *m_p; DMibReturnsPart() CTextB const &f_T() const; }; CVwB fg_VwB(CValue const &_v); struct CBf { CValue const *m_p; unsigned m_a : 3; char m_c; short m_s; DMibReturnsPart() CText const &f_T() const; }; CBf fg_Bf(CValue const &_v); struct CUni { union { CValue const *m_p; int m_n; }; DMibReturnsPart() CText const &f_T() const; }; CUni fg_Uni(CValue const &_v); struct CUniN { union { CValue const *m_p; __UINTPTR_TYPE__ m_n; }; DMibReturnsPart() CText const &f_T() const; }; CUniN fg_UniN(CValue const &_v); struct CLm { DMibReturnsPart() CText const &f_T() const; CValue const *m_p; decltype([] { }) m_f; }; CLm fg_Lm(CValue const &_v); struct CInB { CText const &m_r; DMibReturnsPart() CText const &f_T() const; }; struct CMpt { CText CValue::*m_pm; CValue const *m_p; DMibReturnsPart() CText const &f_T() const; }; CMpt fg_Mpt(CValue const &_v); struct CTd { CValue const *m_p; CTd(CTd const &); CTd(CValue const &); DMibReturnsPart() CText const &f_T() const; }; struct CEmpt { DMibReturnsPart() CText const &f_T() const; }; CEmpt fg_Empt(CValue const &_v); void fg_Chg(CValue &_v);
// CHECK-MESSAGES: :[[@LINE-1]]:1918: warning: 'm_p' holds a pointer to const in a union with 'm_n', through which it is read back without const; take the union apart, or give both members the same{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:2050: warning: 'm_p' holds a pointer to const in a union with 'm_n', through which it is read back without const; take the union apart, or give both members the same{{.*}}
extern bool g_b;
void n01(CValue const &_v, CValue const *_p) { CText const &r = fg_Vw(_v).f_T(); fg_Use(r); } // W (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n02(CValue const &_v, CValue const *_p) { CText const *p = fg_Vw(_v).f_Tp(); fg_Use(*p); } // W by a pointer (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n03(CValue const &_v, CValue const *_p) { CText const &r = fg_VwD(_v).f_T(); fg_Use(r); } // W a default argument is a temporary value
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n04(CValue const &_v, CValue const *_p) { CText const &r = fg_Vw2(_v).f_T(); fg_Use(r); } // W the same, two pointers
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n05(CValue const &_v, CValue const *_p) { CText const &r = fg_Vw2R(_v).f_T(); fg_Use(r); } // W the same, declared
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n06(CValue const &_v, CValue const *_p) { CText const &r = fg_Vw2(_v, CValue()).f_T(); fg_Use(r); } // W a temporary beside
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n07(CValue const &_v, CValue const *_p) { CText const &r = fg_VwNone().f_T(); fg_Use(r); } // W made of nothing
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n08(CValue const &_v, CValue const *_p) { CText const &r = fg_VwN(1).f_T(); fg_Use(r); } // W made of a number
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n09(CValue const &_v, CValue const *_p) { CText const &r = fg_Vw(*g_pV).f_T(); fg_Use(r); } // W what a global points to (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n10(CValue const &_v, CValue const *_p) { CText const &r = fg_VwP(g_pV).f_T(); fg_Use(r); } // W the same pointer (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n11(CValue const &_v, CValue const *_p) { CText const &r = fg_Vw(**g_ppV).f_T(); fg_Use(r); } // W two deep (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n12(CValue const &_v, CValue const *_p) { CText const &r = fg_Vw(*fg_Find()).f_T(); fg_Use(r); } // W not told
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n13(CValue const &_v, CValue const *_p) { CText const &r = fg_VwP(fg_Find()).f_T(); fg_Use(r); } // W not told
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n14(CValue const &_v, CValue const *_p) { CText const &r = fg_VwP(nullptr).f_T(); fg_Use(r); } // W null (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n15(CValue const &_v, CValue const *_p) { CText const &r = fg_VwP(_p).f_T(); fg_Use(r); } // W a pointer parameter (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n16(CValue const &_v, CValue const *_p) { CText const &r = g_pfVw(_v).f_T(); fg_Use(r); } // W a function pointer (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n17(CValue const &_v, CValue const *_p) { CText const &r = g_Mk.f_Vw(_v).f_T(); fg_Use(r); } // W a member function (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n18(CValue const &_v, CValue const *_p) { CText const &r = fg_Mk().f_Vw(_v).f_T(); fg_Use(r); } // W of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n19(CValue const &_v, CValue const *_p) { CText const &r = fg_Mk().f_Own().f_T(); fg_Use(r); } // W of what a temporary has
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n20(CValue const &_v, CValue const *_p) { CText const &r = g_Mk(_v).f_T(); fg_Use(r); } // W (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n21(CValue const &_v, CValue const *_p) { CText const &r = CVwC(_v).f_T(); fg_Use(r); } // C constructed, a default number
void n22(CValue const &_v, CValue const *_p) { CText const &r = CVwC(_v, CValue()).f_T(); fg_Use(r); } // W constructed with a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n23(CValue const &_v, CValue const *_p) { CText const &r = CVwDef().f_T(); fg_Use(r); } // W a default of the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n24(CValue const &_v, CValue const *_p) { CText const &r = CVwInit{_v}.f_T(); fg_Use(r); } // W an aggregate (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n25(CValue const &_v, CValue const *_p) { CText const &r = CVwInit{CValue()}.f_T(); fg_Use(r); } // W an aggregate of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n26(CValue const &_v, CValue const *_p) { CText const &r = CVwInitT{.m_n = 1}.f_T(); fg_Use(r); } // W a default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n27(CValue const &_v, CValue const *_p) { CText const &r = fg_VwH(CHoldVw{&_v}).f_T(); fg_Use(r); } // W by a holder (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n28(CValue const &_v, CValue const *_p) { CValue x; CText const *p; { CValue y; p = fg_VwH(CHoldVw{&y}).f_Tp(); } fg_Use(*p); } // W by a holder, ended
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n29(CValue const &_v, CValue const *_p) { CText const &r = fg_VwH(CHoldVw{g_b ? &_v : fg_Find()}).f_T(); fg_Use(r); } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n30(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; CHoldVw h{&y}; p = fg_VwH(h).f_Tp(); } fg_Use(*p); } // W by a named holder, ended
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n31(CValue const &_v, CValue const *_p) { CText const *p; { TUqV<CValue> u; p = fg_Vw(*u).f_Tp(); } fg_Use(*p); } // W owned by a local that ended
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n32(CValue const &_v, CValue const *_p) { TUqV<CValue> u; CText const &r = fg_Vw(*u).f_T(); fg_Use(r); } // W owned by a local (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n33(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; p = fg_Vw(g_b ? y : _v).f_Tp(); } fg_Use(*p); } // W one of two ended
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n34(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; auto l = [&] { return fg_Vw(y); }; p = l().f_Tp(); } fg_Use(*p); } // W by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n35(CValue const &_v, CValue const *_p) { CText const *p; { CValue y; CVw w = fg_Vw(y); p = CVw(w).f_Tp(); } fg_Use(*p); } // W a copy of a view of what ended
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n36(CValue const &_v, CValue const *_p) { CVw w = fg_Vw(CValue()); CText const &r = CVw(w).f_T(); fg_Use(r); } // W a copy of a view of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n37(CValue const &_v, CValue const *_p) { CText const &r = fg_VwR(fg_VwR(_v).m_p[0]).f_T(); fg_Use(r); } // W a chain (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n38(CValue const &_v, CValue const *_p) { CText const *p = nullptr; for (int i = 0; i < 2; ++i) { CValue y; if (p) fg_Use(*p); p = fg_Vw(y).f_Tp(); } } // W the round before
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void n39(CValue const &_v, CValue const *_p) { CText const &r = fg_VwB(_v).f_T(); fg_Use(r); } // W a class derived from a string (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n40(CValue const &_v, CValue const *_p) { CText const &r = fg_Bf(_v).f_T(); fg_Use(r); } // W small numbers (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n41(CValue const &_v, CValue const *_p) { CText const &r = fg_Uni(_v).f_T(); fg_Use(r); } // C a union
void n42(CValue const &_v, CValue const *_p) { CText const &r = fg_UniN(_v).f_T(); fg_Use(r); } // W a union with a wide number
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n43(CValue const &_v, CValue const *_p) { CText const &r = fg_Lm(_v).f_T(); fg_Use(r); } // W a callable
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n44(CValue const &_v, CValue const *_p) { CText const &r = CInB{g_Text}.f_T(); fg_Use(r); } // W a reference to a string (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n45(CValue const &_v, CValue const *_p) { CText const &r = fg_Mpt(_v).f_T(); fg_Use(r); } // W a member pointer (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n46(CValue const &_v, CValue const *_p) { CText const &r = CTd(_v).f_T(); fg_Use(r); } // C a copy written, no destructor
void n47(CValue const &_v, CValue const *_p) { CText const &r = fg_Empt(_v).f_T(); fg_Use(r); } // C an empty class
void n48(CValue const &_v, CValue const *_p) { CValue y; CText const &r = fg_Vw(y).f_T(); y = CValue(); fg_Use(r); } // W the value changed after (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n49(CValue const &_v, CValue const *_p) { thread_local CValue y; CText const &r = fg_Vw(y).f_T(); fg_Use(r); } // W thread local (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n50(CValue const &_v, CValue const *_p) { static CValue y; g_pText = fg_Vw(y).f_Tp(); } // W static (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void n51(CValue const &_v, CValue const *_p) { CValue *y = new CValue; CText const &r = fg_Vw(*y).f_T(); delete y; fg_Use(r); } // W the heap, ended
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n52(CValue const &_v, CValue const *_p) { CValue a[2]; CText const &r = fg_Vw(a[1]).f_T(); fg_Use(r); } // W an element (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n53(CValue const &_v, CValue const *_p) { g_pText = fg_Vw(_v).f_Tp(); } // W beyond the call
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void n54(CValue const &_v, CValue const *_p) { auto l = [&] { CText const &r = fg_Vw(_v).f_T(); fg_Use(r); }; l(); } // W in a closure (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n55(CValue const &_v, CValue const *_p) { CText const &r = static_cast<CVw &&>(fg_Vw(_v)).f_T(); fg_Use(r); } // W a cast (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n56(CValue const &_v, CValue const *_p) { CText const &r = (fg_B(), fg_Vw(_v)).f_T(); fg_Use(r); } // W (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n57(CValue const &_v, CValue const *_p) { CText const &r = (g_b ? fg_Vw(_v) : fg_Vw(CValue())).f_T(); fg_Use(r); } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void n58(CValue const &_v, CValue const *_p) { CText t = fg_Vw(CValue()).f_T(); fg_Use(t); } // C copied in time
CVw v01(CValue const &_v) { return fg_Vw(_v); } // C by value
CText const *v02(CValue const &_v) { return fg_Vw(_v).f_Tp(); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
CText v03() { return fg_Vw(CValue()).f_T(); } // C copied
CVw v04() { return fg_VwR(CValue()); } // W by value, declared
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
CText const &v05() { return fg_Vw(g_Value).f_T(); } // W a global's (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
struct CSt2 { CValue m_V; CValue *m_pV; TUqV<CValue> m_u; CText const *m_pT; CText const &v06() const { return fg_Vw(m_V).f_T(); } // W a member's (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
	CText const &v07() const { return fg_Vw(*m_pV).f_T(); } // W what a member points to (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
	CText const &v08() const { return fg_Vw(*m_u).f_T(); } // W what a member owns (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
	void v09(CValue const &_v) { m_pT = fg_Vw(_v).f_Tp(); } // W beyond
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
	void v10() { m_pT = fg_Vw(m_V).f_Tp(); } // W (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
};
