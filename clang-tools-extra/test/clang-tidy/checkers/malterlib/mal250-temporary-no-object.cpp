// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A pointer or reference to a string that a temporary has none of, itself or in storage of its own, is no view of the temporary:
// what a class that only refers to a value gives of that value (7.5.1, R224). Only where that is told: the class is seen whole
// and owns nothing, and all it was made of lives on. Anything else is reported, and so is what keeps the temporary itself.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
namespace NMib::NStr { struct CStrTraits_CStr { }; template <typename t_CTraits> struct TCStr { TCStr(); TCStr(TCStr const &); ~TCStr(); bool f_IsEmpty() const; char *m_pData; }; }
using CText = NMib::NStr::TCStr<NMib::NStr::CStrTraits_CStr>; void fg_Use(CText const &); inline CText const *g_pText; inline CText g_Text; bool fg_B();
// The YAML generator's form
struct CValue; template <typename t_CValueBase> struct TCYamlConstView { explicit TCYamlConstView(t_CValueBase const &_Value); CText const &f_LeadingComment() const; private: t_CValueBase const &mp_Value; };
struct CValue { CValue(); CValue(CValue const &); ~CValue(); TCYamlConstView<CValue> f_Yaml() const; CText m_Comment; }; CValue fg_MkValue(); inline CValue g_Value; TCYamlConstView<CValue> fg_AnyView(); CValue const &fg_AnyValue();
template <typename tf_CYamlView> CText const &fg_LeadingComment(DMibReturnsPart() tf_CYamlView const &_Yaml);
void a01(CValue const &_Value) { auto const &Comment = fg_LeadingComment(_Value.f_Yaml()); fg_Use(Comment); } // C the string is the value's
void a02() { CValue Value; auto const &Comment = fg_LeadingComment(Value.f_Yaml()); fg_Use(Comment); } // C a local that lives on
void a03() { auto const &Comment = fg_LeadingComment(fg_MkValue().f_Yaml()); fg_Use(Comment); } // W the value is a temporary too
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Comment', which can be read after that; keep it onl{{.*}}
void a04() { CText const *p; { CValue Value; p = &fg_LeadingComment(Value.f_Yaml()); } fg_Use(*p); } // W the value ended
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
CText const &a05(CValue const &_Value) { return fg_LeadingComment(_Value.f_Yaml()); } // W returned: nothing here says of whom
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
void a06(CValue const &_Value) { g_pText = &fg_LeadingComment(_Value.f_Yaml()); } // W kept beyond the call
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a07() { g_pText = &fg_LeadingComment(g_Value.f_Yaml()); } // C a global's
void a08() { auto const &Comment = fg_LeadingComment(fg_AnyView()); fg_Use(Comment); } // W it isn't told what it refers to
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Comment', which can be read after that; keep it onl{{.*}}
void a09() { auto const &Comment = fg_LeadingComment(fg_AnyValue().f_Yaml()); fg_Use(Comment); } // W nor here
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Comment', which can be read after that; keep it onl{{.*}}
void a10(CValue const &_Value) { auto const &Comment = fg_LeadingComment(TCYamlConstView<CValue>(_Value)); fg_Use(Comment); } // C made here
CValue const &a11(CValue const &_Value) { CValue const *p = nullptr; { CValue Value; auto const &Comment = fg_LeadingComment(Value.f_Yaml()); fg_Use(Comment); } return *p; } // C
struct COwner { CValue m_Value; void f_01() { auto const &Comment = fg_LeadingComment(m_Value.f_Yaml()); fg_Use(Comment); } }; // C a member's
// Not told: each of these can have the string
template <typename T> struct TCUnique { T *m_p; TCUnique(); TCUnique(TCUnique &&); ~TCUnique(); }; struct CInterface { virtual void f() = 0; virtual ~CInterface(); };
#define MAKE(d_Name, ...) struct d_Name { d_Name(CValue const &_v); __VA_ARGS__ }; void fg_##d_Name(CValue const &_v) { auto const &Text = fg_LeadingComment(d_Name(_v)); fg_Use(Text); }
#define GET CText const &f_LeadingComment() const;
MAKE(CHasIt, CText m_t; GET) // W a part
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CHasValue, CValue m_v; GET) // W a part of a part
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CHasArray, CText m_a[2]; GET) // W elements
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(COwns, TCUnique<CText> m_p; GET) // W owned
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(COwnsInterface, TCUnique<CInterface> m_p; GET) // W behind an interface it owns
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CPoly, virtual void f(); CValue const &m_r; GET) // W polymorphic
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CRaw, alignas(8) unsigned char m_a[32]; GET) // W storage
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CInts, int m_a[8]; GET) // W storage of ints
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CNumber, unsigned long long m_n; GET) // W an address kept as a number
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CPlainPointer, CText *m_p; GET) // W a pointer to one, no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CPointers, CText **m_p; GET) // W and to such a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CVoid, void *m_p; GET) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CPimpl, struct CIn; CIn *m_p; GET) // W a class not seen
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CCallable, struct CF { CValue const *m_p; void operator () () const; }; CF m_f; GET) // W a function object
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CWritten, CValue const &m_r; ~CWritten(); GET) // W a destructor that can end something
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CVirtualBase, struct CB { }; struct CD : virtual CB { }; CD m_d; GET) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Text', which can be read after that; keep it only i{{.*}}
MAKE(CPlain, CValue const &m_r; int m_n; bool m_b; enum { E } m_e; double m_f; void (*m_pf)(); GET) // C seen whole, owns nothing
MAKE(CNested, struct CI { CValue const *m_p; int m_n; }; struct CJ : CI { }; CJ m_j; CValue const *m_a[2]; GET) // C at any depth
// What isn't a string stays reported, whatever the class
struct CTx { int m_n; ~CTx(); }; struct CTxView { CValue const &m_r; DMibReturnsPart() CTx const &f_T() const; }; CTxView fg_TxView(CValue const &); inline int g_n;
void b01(CValue const &_v) { CTx const &r = fg_TxView(_v).f_T(); g_n = r.m_n; } // W it could refer to the temporary in turn
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
struct CKeepsView { CKeepsView(DMibKeepsArgument TCYamlConstView<CValue> const &_v); ~CKeepsView(); void *m_p; void f_Run() const; };
void b02(CValue const &_v) { CKeepsView K(_v.f_Yaml()); K.f_Run(); } // W the temporary itself is kept
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'K', which can be read after that; keep it only in w{{.*}}
void b03(CValue const &_v) { TCYamlConstView<CValue> const *p = &static_cast<TCYamlConstView<CValue> const &>(_v.f_Yaml()); fg_Use(p->f_LeadingComment()); } // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// What a view is made of: default arguments too, and what a source itself refers to
struct CEx { explicit CEx(CValue const &_v); DMibReturnsPart() CText const &f_T() const; private: CValue const &m_r; }; CEx fx(CValue const &_v); CEx fxD(CValue const &_v, CValue const &_d = CValue()); CEx fxE(CEx const &_e); CEx fxNull(CValue const &_v, CValue const *_p = nullptr);
struct CHold { CValue const *m_p; }; CEx fxH(CHold const &_h); CValue *fg_Find();
void c01(CValue const &_v) { CText const &r = fx(_v).f_T(); fg_Use(r); } // C
void c02(CValue const &_v) { CText const &r = fxD(_v).f_T(); fg_Use(r); } // W a default argument is a temporary value
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void c03(CValue const &_v) { CText const &r = fxD(_v, _v).f_T(); fg_Use(r); } // C
void c04(CValue const &_v) { CText const &r = fxNull(_v).f_T(); fg_Use(r); } // C a null default
void c05() { CEx e = fx(CValue()); CText const &r = fxE(e).f_T(); fg_Use(r); } // W a view that lives, of a value that is gone
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void c06() { CHold h{fg_Find()}; CText const &r = fxH(h).f_T(); fg_Use(r); } // W a holder that lives, of what isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void c07(CHold const &_h) { CText const &r = fxH(_h).f_T(); fg_Use(r); } // C a parameter's content is the caller's, as it is itself
void c08(CValue const &_v) { CEx e(_v); for (int i = 0; i < 2; ++i) { CText const &r = fxE(e).f_T(); fg_Use(r); e.~CEx(); } } // W used for more than reading
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void c09() { CValue Value; CValue &Other = Value; auto const &Comment = fg_LeadingComment(Value.f_Yaml()); fg_Use(Comment); (void)Other; } // W named otherwise: not told
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Comment', which can be read after that; keep it onl{{.*}}
void c10() { CValue Value = fg_MkValue(); auto const &Comment = fg_LeadingComment(Value.f_Yaml()); fg_Use(Comment); } // W what the call puts in it isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'Comment', which can be read after that; keep it onl{{.*}}
void c11(CValue _Value) { auto const &Comment = fg_LeadingComment(_Value.f_Yaml()); fg_Use(Comment); } // C a parameter by value
// What the caller, a member or a global has is as valid as itself only while this body just reads it
struct CKept { CKept(); CKept(DMibKeepsArgument CValue const &_v); CKept(CKept const &); CKept &operator = (CKept const &); void f_Set(DMibKeepsArgument CValue const &_v); void f_Fill(CValue const &_v); int f_N() const; CValue const *m_p; }; CEx fxK(CKept const &_k); inline CKept g_Kept; inline CValue *g_pValue;
void f01() { auto const &C = fg_LeadingComment(g_pValue->f_Yaml()); delete g_pValue; fg_Use(C); } // W ended here
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'C', which can be read after that; keep it only in w{{.*}}
void f02() { auto const &C = fg_LeadingComment(g_pValue->f_Yaml()); fg_Use(C); } // C only read
void f03(CKept &_c, CValue const &_v) { CText const *p; { CValue y; _c.f_Set(y); p = &fxK(_c).f_T(); _c.f_Set(_v); } fg_Use(*p); } // W given something to keep
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:111: warning: '_v' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void f04(CKept &_c, CValue const &_v) { CText const *p; { CValue y; _c = CKept(y); p = &fxK(_c).f_T(); _c = CKept(_v); } fg_Use(*p); } // W assigned
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void f05(CKept _c) { CText const *p; { CValue y; _c.f_Set(y); p = &fxK(_c).f_T(); } fg_Use(*p); } // W a parameter by value
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void f06(CValue const &_v) { CText const *p; { CValue y; g_Kept = CKept(y); p = &fxK(g_Kept).f_T(); g_Kept = CKept(_v); } fg_Use(*p); } // W a global
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void f07(CKept &_c) { CText const &r = fxK(_c).f_T(); if (_c.f_N()) fg_Use(r); } // C only read
void f08(CKept &_c, CValue const &_v) { CKept &r = _c; CText const *p; { CValue y; r = CKept(y); p = &fxK(_c).f_T(); } fg_Use(*p); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void f09(CKept &_c, CKept &_o, CValue const &_v) { CText const *p; { CValue y; _o.f_Set(y); p = &fxK(_c).f_T(); } fg_Use(*p); } // W the other parameter can be the same object
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void f10(CKept &_c, CValue const &_v) { _c.f_Fill(_v); CText const &r = fxK(_c).f_T(); fg_Use(r); } // C an undeclared function keeps nothing: its own body is asked
struct CHasKept { CKept m_k; CValue *m_pV; int m_n; CValue const &m_r; void f_01() { CText const *p; { CValue y; m_k.f_Set(y); p = &fxK(m_k).f_T(); } fg_Use(*p); } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
	void f_02() { auto const &C = fg_LeadingComment(m_pV->f_Yaml()); delete m_pV; fg_Use(C); } // W what a member points to, ended
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'C', which can be read after that; keep it only in w{{.*}}
	void f_03() { auto const &C = fg_LeadingComment(m_pV->f_Yaml()); m_n = 1; fg_Use(C); } // C another member is changed
	void f_04() { auto const &C = fg_LeadingComment(m_pV->f_Yaml()); m_pV = nullptr; fg_Use(C); } }; // W (limit) the pointer given another
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'C', which can be read after that; keep it only in w{{.*}}
template <typename T> struct TCInline; template <typename R> struct TCInline<R ()> { template <typename F> TCInline(F &&_f) { } ~TCInline(); int f_N() const; alignas(8) char m_Data[24]; }; CEx fxI(TCInline<int ()> const &_f);
void f11() { TCInline<int ()> f = [k = CKept(CValue())] { return k.f_N(); }; CText const &r = fxI(f).f_T(); fg_Use(r); } // W what it keeps in its bytes isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:95: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
CEx fxV(NMib::NContainer::TCVector<CValue const *> const &_v);
void f12() { NMib::NContainer::TCVector<CValue const *> v; { CValue y; v.f_Insert(&y); } CText const &r = fxV(v).f_T(); fg_Use(r); } // W a container of what ended
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
// What a closure written in the body changes counts, and a store into a local pointer changes only that
template <typename F> void fg_RunIt(DMibRunsGivenFunctionInPlace F &&_f); struct CListed { CListed *m_pN; };
struct CWithClosure { CValue *m_pV; CKept m_k; int m_n;
	void g_01() { auto const &C = fg_LeadingComment(m_pV->f_Yaml()); auto l = [this] { delete m_pV; }; l(); fg_Use(C); } // W ended in a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'C', which can be read after that; keep it only in w{{.*}}
	void g_02() { auto const &C = fg_LeadingComment(m_pV->f_Yaml()); fg_RunIt([&] { delete m_pV; }); fg_Use(C); } // W in one that is run in place
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'C', which can be read after that; keep it only in w{{.*}}
	void g_03() { auto const &C = fg_LeadingComment(m_pV->f_Yaml()); auto l = [this] { m_n = 2; }; l(); fg_Use(C); } // C another member
	void g_04() { auto const &C = fg_LeadingComment(m_pV->f_Yaml()); auto l = [this](auto _x) { m_pV = _x; }; l(nullptr); fg_Use(C); } }; // W in a generic one
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'C', which can be read after that; keep it only in w{{.*}}
void g05(CKept &_c, CValue const &_v) { CText const *p; { CValue y; auto l = [&] { _c.f_Set(y); }; l(); p = &fxK(_c).f_T(); } fg_Use(*p); } // W given to keep in one
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void g06(CKept &_c) { auto l = [&] { return _c.f_N(); }; CText const &r = fxK(_c).f_T(); if (l()) fg_Use(r); } // C only read in one
void g07() { auto const &C = fg_LeadingComment(g_pValue->f_Yaml()); auto l = [] { delete g_pValue; }; l(); fg_Use(C); } // W a global's
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'C', which can be read after that; keep it only in w{{.*}}
void g08(CValue const &_v) { int i = 0; int const *q = nullptr; q = &i; auto const &C = fg_LeadingComment(_v.f_Yaml()); fg_Use(C); g_n = *q; } // C a local pointer is given another value
void g09(CValue const &_v, CListed *_p) { auto const &C = fg_LeadingComment(_v.f_Yaml()); for (CListed *q = _p; q; q = q->m_pN) fg_Use(C); } // C a list is walked
void g10(CKept &_c, CKept &_o, CValue const &_v) { CKept *q = nullptr; q = &_c; CText const *p; { CValue y; *q = CKept(y); p = &fxK(_c).f_T(); } fg_Use(*p); } // W through one
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
inline void *operator new(__SIZE_TYPE__, void *_p, int) noexcept { return _p; }
void g11(CKept &_c, CValue const &_v) { CText const *p; { CValue y; new (&_c, 1) CKept(y); p = &fxK(_c).f_T(); } fg_Use(*p); } // W made anew in place
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void g12(CKept &_c, CValue const &_v) { CText const *p; { CValue y; CKept z(y); __builtin_memcpy((void *)&_c, &z, sizeof z); p = &fxK(_c).f_T(); } fg_Use(*p); } // W copied as bytes
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
