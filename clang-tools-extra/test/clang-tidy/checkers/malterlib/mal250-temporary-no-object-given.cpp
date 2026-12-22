// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What a temporary view gives of a value (7.5.1, R224; mal250-temporary-no-object), the reviewer's forms: given to a keeper, assigned and ended. What an
// undeclared call changes is no change here: its own body is asked.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
inline int g_n;
inline void *operator new(unsigned long, void *_p) noexcept { return _p; }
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

struct CHc { CHc(CValue const &_v); CHc(CHc const &); CHc(); CValue const *m_p; void f_Set(CValue const &_v); void f_SetK(DMibKeepsArgument CValue const &_v); void f_Rd() const; CHc &operator = (CHc const &); }; CEx fxC(CHc const &_h); CEx fxCP(CHc const *_h); void fg_Fill(CHoldVw &_h, CValue const &_v); void fg_FillC(CHc &_h, CValue const &_v); void fg_FillN(CHc &_h); void fg_Reset(CHoldVw &_h); void fg_ReadC(CHc const &_h); extern CHoldVw g_Hv; extern CHc g_Hc; struct CHr2 { CHr2(CHc &_h); void f_Go(); CHc *m_p; }; struct CHh { CHh(CHc const &_h); CHc const *m_p; }; CEx fxHh(CHh const &_h); struct CPtrs { CValue const *const *m_pp; }; CEx fxPP(CValue const *const *_pp); CHc fg_MkHc(CValue const &_v); struct COwnV { COwnV(); COwnV(COwnV const &); ~COwnV(); CText m_t; CValue m_v; }; CEx fxOv(COwnV const &_o); CEx fxVec(NMib::NContainer::TCVector<CValue const *> const &_v); CEx fxFu(NMib::NFunction::TCFunction<CValue const & ()> const &_f);
void fg_May9();
void fg_FillK(CHc &_h, DMibKeepsArgument CValue const &_v); template <typename T> struct TCBf { TCBf(); TCBf(TCBf const &); ~TCBf(); void f_Insert(T const &_v); T *m_pD; int m_n; }; template <typename T> struct TCFn; template <typename R, typename... A> struct TCFn<R (A...)> { template <typename F> TCFn(F &&_f) { m_pV = new F(static_cast<F &&>(_f)); } TCFn(TCFn const &); ~TCFn(); R operator () (A... _a) const; void *m_pV; char m_Data[24]; }; template <typename R, typename... A> struct TCFi; template <typename R, typename... A> struct TCFi<R (A...)> { template <typename F> TCFi(F &&_f) { new ((void *)m_Data) F(static_cast<F &&>(_f)); } TCFi(TCFi const &); ~TCFi(); R operator () (A... _a) const; alignas(8) char m_Data[24]; }; CEx fxBf(TCBf<CValue const *> const &_v); CEx fxBh(TCBf<CHc> const &_v); CEx fxFn(TCFn<int ()> const &_f); CEx fxFi(TCFi<int ()> const &_f); struct CKp { CKp(CValue const &_v); CKp(CKp const &); ~CKp(); CValue const *m_p; }; CEx fxKp(CKp const &_k); struct CBx { CBx(CValue const &_v); CBx(CBx const &); ~CBx() { delete m_p; } CValue *m_p; }; CEx fxBx(CBx const &_k); struct CIds { CIds(CValue const &_v); unsigned long m_u; }; CEx fxId(CIds const &_k); struct CPim; struct CPh { CPh(CValue const &_v); CPh(CPh const &); ~CPh(); CPim *m_pI; }; CEx fxPh(CPh const &_k); extern CValue *g_pVw; extern NMib::NContainer::TCVector<CValue> g_Vec;
struct CPr2 { CHc a; CHc b; }; CPr2 fg_Pr(CValue const &_v);
struct CKd { CKd(); CKd(DMibKeepsArgument CValue const &_v); CKd(CKd const &); CKd &operator = (CKd const &); CValue const *m_p; void f_SetK(DMibKeepsArgument CValue const &_v); }; CEx fxK(CKd const &_h); extern CKd g_K; struct CDf { CDf(CValue const &_v = CValue()); CValue const *m_p; }; CEx fxDf(CDf const &_h); struct CAg { CValue const *m_p; int m_i; }; CEx fxAg(CAg const &_h); extern CAg g_Ag;

void n01(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; _c = CKd(y); // C the assignment
 p = fxK(_c).f_Tp(); // W the caller's, declared constructor
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 _c = CKd(_v); } fg_Use(*p);
 }
void n02(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; _b = CKd(y); // C the assignment
 p = fxK(_b).f_Tp(); // W by value, declared constructor
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 } fg_Use(*p);
 }
void n03(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; g_K = CKd(y); // C the assignment
 p = fxK(g_K).f_Tp(); // W a global, declared constructor
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 g_K = CKd(_v); } fg_Use(*p);
 }
void n04(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; _b.f_SetK(y); // C the giving
 p = fxK(_b).f_Tp(); // W by value, declared keeps
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 } fg_Use(*p);
 }
void n05(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; _c.f_SetK(y); // C the giving
 p = fxK(_c).f_Tp(); // W the caller's, declared keeps
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 _c.f_SetK(_v); } fg_Use(*p);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '_v' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
 }
void n06(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CDf h; // C 
 CText const &r = fxDf(h).f_T(); fg_Use(r); // W a default argument of a local
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
 }
void n07(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; _g = CAg{&y, 1}; // W the assignment (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'y' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
 p = fxAg(_g).f_Tp(); // W the caller's, an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 _g = CAg{&_v, 1}; } fg_Use(*p);
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: '_v' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
 }
void n08(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; _a = CAg{&y, 1}; // W the assignment (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'y' ends with its scope, but what refers to it is kept here in '_a', which is declared in a scope enclosing 'y''s and can be read after 'y' ends; keep{{.*}}
 p = fxAg(_a).f_Tp(); // W by value, an aggregate
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 } fg_Use(*p);
 }
void n09(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; _pv = &y; // W the assignment (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'y' ends with its scope, but what refers to it is kept here in '_pv', which is declared in a scope enclosing 'y''s and can be read after 'y' ends; kee{{.*}}
 p = fx(*_pv).f_Tp(); // W a pointer parameter given another
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 } fg_Use(*p);
 }
void n10(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const *p; { CValue y; g_pVw = &y; // W the assignment (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: 'y' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
 p = fx(*g_pVw).f_Tp(); // W a global pointer given another
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 g_pVw = nullptr; } fg_Use(*p);
 }
void n11(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { _b = CKd(CValue()); // C the assignment
 CText const &r = fxK(_b).f_T(); // W by value, of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
 fg_Use(r);
 }
void n12(CValue const &_v, CKd &_c, CKd _b, CValue *_pv, CAg &_g, CAg _a) { CText const &r = fx(*g_pVw).f_T(); // W a global's, deleted here
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
 delete g_pVw; // C the end
 g_pVw = nullptr; fg_Use(r); // C the use
 }
struct CSt7 { CKd m_c; CValue *m_pV; CValue m_V; void s1() { CText const *p; { CValue y; m_c.f_SetK(y); // C the giving
 p = fxK(m_c).f_Tp(); // W a member, declared keeps
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 m_c.f_SetK(m_V); } fg_Use(*p); }
 void s2() { CText const *p; { CValue y; m_c = CKd(y); // C the assignment
 p = fxK(m_c).f_Tp(); // W a member, declared constructor
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 m_c = CKd(m_V); } fg_Use(*p); }
 void s3() { CText const &r = fx(*m_pV).f_T(); // W a member's, deleted here
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
 delete m_pV; // C the end
 m_pV = nullptr; fg_Use(r); } // C the use
 void s4() { CText const *p; { CValue y; m_pV = &y; // W the assignment (reported: not told)
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'y' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
 p = fx(*m_pV).f_Tp(); // W a member pointer given another
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
 m_pV = nullptr; } fg_Use(*p); }
};
