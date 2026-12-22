// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A pointer or reference to a string that a temporary has none of, itself or in storage of its own, is no view of the temporary:
// what a class that only refers to a value gives of that value (7.5.1, R224). Only where that is told: the class is seen whole
// and owns nothing, and all it was made of lives on. Anything else is reported, and so is what keeps the temporary itself.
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
