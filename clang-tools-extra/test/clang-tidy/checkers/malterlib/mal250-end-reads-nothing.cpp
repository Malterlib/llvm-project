// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// A destructor declared DMibEndReadsNothing (R329) reads nothing through the pointers, references and views of its object: where a view
// is put in one that ends later it is believed, as one that is defaulted; its own body is held to it, not the ends of its members and
// bases. Another function's body isn't read: a destructor that is written and declares nothing can read, also an empty one.
#include "malterlib-actor-phase.h"
struct CO { int m_n = 0; }; void fg_R(CO const *_p); void fg_N(); void fg_This(void *_p); struct CTxt { CTxt(); ~CTxt(); void f_Clear(); char *m_p; }; struct CNum { int m_a; void f_Zero(); }; extern int g_n;
#define N DMibEndReadsNothing
struct B01 { N ~B01() {} CO *m_p = nullptr; }; // C empty
struct B02 { N ~B02() { m_p = nullptr; } CO *m_p = nullptr; }; // C given another value
struct B03 { N ~B03() { if (m_p) ++g_n; if (!m_p) fg_N(); if (m_p == nullptr) fg_N(); (void)m_p; } CO *m_p = nullptr; }; // C tested, compared, dropped
struct B04 { N ~B04() { m_n = 0; m_N.f_Zero(); fg_N(); } int m_n; CNum m_N; CO *m_p = nullptr; }; // C members that refer to nothing
struct B05 { N ~B05() { (void)sizeof(*m_p); } CO *m_p = nullptr; }; // C not evaluated
struct B06 { N ~B06() { for (int i = 0; i < 2; ++i) m_a[i] = nullptr; } CO *m_a[2]; }; // C an array of them
struct B07 { static void fs_X(); static int ms_n; N ~B07() { fs_X(); this->fs_X(); ++ms_n; } CO *m_p = nullptr; }; // C static ones
struct B08 { struct { CO *m_p; int m_n; }; N ~B08() { m_p = nullptr; m_n = 0; } }; // C in an anonymous struct
struct B09 { N ~B09() = default; CO *m_p = nullptr; }; // C defaulted
struct B10 { N ~B10(); CO *m_p = nullptr; }; B10::~B10() {} // C defined outside
struct W01 { N ~W01() { m_p->m_n = 0; } CO *m_p = nullptr; }; // W written through
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '~W01' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W02 { N ~W02() { g_n = m_p->m_n; } CO *m_p = nullptr; }; // W read
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '~W02' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W03 { N ~W03() { delete m_p; } CO *m_p = nullptr; }; // W deleted
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: '~W03' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W04 { N ~W04() { fg_R(m_p); } CO *m_p = nullptr; }; // W given on
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: '~W04' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W05 { N ~W05() { fg_This(this); } CO *m_p = nullptr; }; // W the object
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: '~W05' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W06 { void f_X(); N ~W06() { f_X(); } CO *m_p = nullptr; }; // W its function
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '~W06' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W07 { N ~W07() { m_T.f_Clear(); } CTxt m_T; }; // W a member that can refer
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '~W07' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W08 { N ~W08() { auto *p = m_p; p->m_n = 0; } CO *m_p = nullptr; }; // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '~W08' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W09 { N ~W09() { auto &r = *this; r.m_p->m_n = 0; } CO *m_p = nullptr; }; // W by a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '~W09' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W10 { CO &m_r; W10(CO &_r) : m_r(_r) {} N ~W10() { m_r.m_n = 0; } }; // W a reference member
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: '~W10' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W11 { N ~W11() { [this] { m_p->m_n = 0; }(); } CO *m_p = nullptr; }; // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '~W11' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: '~W11' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:34: warning: '~W11' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W12 { N ~W12() { [&] { m_p = nullptr; }(); } CO *m_p = nullptr; }; // ? a closure that has the object
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '~W12' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: '~W12' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W13 { struct { CO *m_p; }; N ~W13() { m_p->m_n = 0; } }; // W in an anonymous struct
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '~W13' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W14 { N ~W14() { for (auto *p : m_a) p->m_n = 0; } CO *m_a[2]; }; // W a loop over them
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '~W14' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W15 { N ~W15() { m_a[0]->m_n = 0; } CO *m_a[2]; }; // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '~W15' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W16 { N ~W16(); CO *m_p = nullptr; }; W16::~W16() { m_p->m_n = 1; } // W defined outside
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '~W16' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
template <typename T> struct TW17 { N ~TW17() { *m_p = T(); } T *m_p = nullptr; }; template struct TW17<int>; // W an instantiation
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '~TW17' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
template <typename T> struct TB11 { N ~TB11() {} T *m_p = nullptr; }; template struct TB11<int>; // C
struct W18 : B01 { N ~W18() { m_p->m_n = 0; } }; // W a base's member
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '~W18' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W19 { N ~W19() { CO *q; q = m_p ? m_p : nullptr; (void)q; } CO *m_p = nullptr; }; // W handed on
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '~W19' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W20 { N ~W20() { *m_pp = nullptr; } CO **m_pp = nullptr; }; // W through a pointer to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '~W20' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W21 { N ~W21() { if (m_p && m_p->m_n) fg_N(); } CO *m_p = nullptr; }; // W tested, then read
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '~W21' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W22 { ~W22(); CO *m_p = nullptr; }; N W22::~W22() {} // W only the later declaration
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '~W22' is declared to read nothing through what its object refers to (DMibEndReadsNothing) here,{{.*}}
struct W23 { N void f_X(); CO *m_p = nullptr; }; // W no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_X' is declared with an annotation ('malterlib-end-reads-nothing') on a declaration kind it isn't for: it credits nothing; see the annotation's documentation for where it is written [malterlib-actor-phase]{{.*}}
struct W24 { struct CIn { CO *m_p; } m_I; N ~W24() { fg_This(&m_I); } }; // W a part given on
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '~W24' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W25 { N ~W25() { asm volatile("" : : "r"(m_p)); } CO *m_p = nullptr; }; // W assembly
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '~W25' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct W26 { N ~W26() { m_p++; } CO *m_p = nullptr; }; // ? stepped
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '~W26' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// What the rule of the ends takes to hold a view isn't free in the body: blocks, bytes, unions, a number that is made a pointer (R334).
struct COpaque; void fg_Opaque(COpaque *); void fg_V(void const *); struct CPol { int m_n = 0; virtual ~CPol(); }; struct CVir : virtual CPol {}; using uptr = unsigned long; using u8 = unsigned char;
struct WB01 { CO *m_p; N ~WB01() { ^{ g_n = m_p->m_n; }(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '~WB01' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: '~WB01' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB02 { CO *m_p; N ~WB02() { CO *q = m_p; ^{ g_n = q->m_n; }(); } }; // W the copy
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '~WB02' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB03 { uptr m_u; N ~WB03() { g_n = ((CO *)m_u)->m_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '~WB03' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB04 { uptr m_u; N ~WB04() { uptr u = m_u + 8; g_n = reinterpret_cast<CO *>(u)->m_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '~WB04' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB05 { uptr m_u; N ~WB05() { g_n = (*(CO **)&m_u)->m_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '~WB05' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB06 { uptr m_u; N ~WB06() { g_n = reinterpret_cast<CO *&>(m_u)->m_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '~WB06' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB07 { uptr m_u; N ~WB07() { g_n = __builtin_bit_cast(CO *, m_u)->m_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '~WB07' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB08 { u8 m_b[8]; N ~WB08() { g_n = (*(CO **)m_b)->m_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '~WB08' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: '~WB08' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB09 { u8 m_b[8]; N ~WB09() { u8 b[8]; for (int i = 0; i < 8; ++i) b[i] = m_b[i]; fg_N(); } }; // W copied
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '~WB09' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB10 { union { CO *m_p; uptr m_u; }; N ~WB10() { uptr u = m_u; (void)u; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: '~WB10' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB11 { union { CO *m_p; u8 m_b[8]; }; N ~WB11() { g_n = m_b[0]; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: '~WB11' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB12 { CVir *m_p; N ~WB12() { CPol *q = nullptr; if (m_p == q) ++g_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: '~WB12' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB13 { CVir *m_p; N ~WB13() { if (static_cast<CPol *>(m_p)) ++g_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '~WB13' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB14 { struct CI { uptr m_u; void f_Set(DMibKeepsArgument CO *_p); int f_Get() const; } m_i; N ~WB14() { g_n = m_i.f_Get(); } }; // W a member that keeps
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: '~WB14' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB15 { CO *m_p; N ~WB15() { g_n = sizeof(int[m_p->m_n]); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '~WB15' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB16 { uptr m_u; N ~WB16() { union { uptr u; CO *p; } x; x.u = m_u; g_n = x.p->m_n; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: '~WB16' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB17 { struct CI { u8 m_b[8]; int f_Get() const; } m_i; N ~WB17() { g_n = m_i.f_Get(); } }; // W bytes in a record
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '~WB17' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB18 { CO *m_p; N ~WB18() { ^{ ^{ g_n = m_p->m_n; }(); }(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '~WB18' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: '~WB18' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:48: warning: '~WB18' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB19 { CO *m_p; N ~WB19() { [&] { ^{ g_n = m_p->m_n; }(); }(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: '~WB19' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:37: warning: '~WB19' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:42: warning: '~WB19' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:51: warning: '~WB19' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB20 { uptr m_a[2]; N ~WB20() { g_n = (**(CO **)m_a).m_n; } }; // W an array of numbers
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '~WB20' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB21 { static WB21 *ms_p; CO *m_p; N ~WB21() { ms_p = this; } }; // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '~WB21' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct BB01 { CO *m_p; static BB01 *ms_p; N ~BB01() { if (ms_p == this) ms_p = nullptr; } }; // C
struct BB02 { CO *m_p; static BB02 *ms_p; N ~BB02() { if (this != ms_p) return; this->ms_p = nullptr; } }; // C
struct cB { }; struct BB03 : cB { CO *m_p; static cB *ms_p; N ~BB03() { if (ms_p == this) ms_p = nullptr; } }; // C the own base
struct BB04 : virtual cB { CO *m_p; static void *ms_p; N ~BB04() { if (ms_p == this) ms_p = nullptr; } }; // C
struct BB05 { u8 m_b[8]; N ~BB05() { m_b[0] = 0; for (int i = 0; i < 8; ++i) m_b[i] = 0; } }; // C
struct BB06 { union { CO *m_p; uptr m_u; }; N ~BB06() { m_u = 0; m_p = nullptr; if (m_p) ++g_n; } }; // C
struct BB07 { uptr m_u; N ~BB07() { g_n += m_u; m_u = 0; if (m_u) ++g_n; } }; // C
struct BB08 { CO *m_p; N ~BB08() { m_p = (CO *)-1; if (m_p == (CO *)1) ++g_n; } }; // C a sentinel
struct BB09 { CO *m_p; N ~BB09() { int k = 0; __block int j = 0; ^{ j = k; }(); g_n = j; } }; // C a block without the object
struct BB10 { CO *m_p; N ~BB10() { if ((void const *)m_p == nullptr) ++g_n; } }; // ? a written cast
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '~BB10' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct BB11 { union { int m_i; float m_f; }; CO *m_p; N ~BB11() { g_n = m_i; } }; // C a union of numbers
struct cB2 { int m_k; }; struct cD2 : cB2 {}; struct BB12 { cD2 *m_p; N ~BB12() { cB2 *q = nullptr; if (m_p == q) ++g_n; } }; // C a base that isn't virtual
struct BB13 { CO *m_p; int m_n; N ~BB13() { union { int i; float f; } x; x.i = m_n; g_n = x.f; g_n = sizeof(m_p->m_n); } }; // C
struct BB14 { CO *m_p; N ~BB14() { if (this) ++g_n; (void)this; } }; // C
struct WB22 { uptr m_u; N ~WB22() { g_n = (*(CO **)(void *)&m_u)->m_n; } }; // W by way of void
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: '~WB22' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct WB23 { uptr m_u; N ~WB23() { fg_Opaque((struct COpaque *)&m_u); } }; // W as a type that isn't known
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '~WB23' is declared to read nothing through what its object refers to (DMibEndReadsNothing),{{.*}}
struct BB15 { CO *m_p; static void *ms_p; N ~BB15() { if (static_cast<void *>(this) == ms_p) ms_p = nullptr; } }; // C a written cast of its address
struct BB16 { CO *m_p; int m_n; N ~BB16() { fg_V(&m_n); } }; // C the address of a number
// the place that stores
struct S01 { B01 m_E; CO m_O; void f() { m_E.m_p = &m_O; } }; // C believed
struct S02 { struct CE { ~CE() {} CO *m_p = nullptr; } m_E; CO m_O; void f() { m_E.m_p = &m_O; } }; // W an empty body isn't read
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct S03 { struct CE { ~CE() = default; CO *m_p = nullptr; } m_E; CO m_O; void f() { m_E.m_p = &m_O; } }; // C
struct S04 { struct CG { ~CG(); CO *m_p = nullptr; }; struct CE { CG m_G; N ~CE() {} } m_E; CO m_O; void f() { m_E.m_G.m_p = &m_O; } }; // W the member's own end
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct S05 { struct CG { ~CG(); CO *m_p = nullptr; }; struct CE : CG { N ~CE() {} } m_E; CO m_O; void f() { m_E.m_p = &m_O; } }; // W the base's own end
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'm_O' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct S06 : B01 { CO m_O; S06() { m_p = &m_O; } }; // C the slab's form
struct CBr { ~CBr() {} CO *m_p = nullptr; }; struct S07 : CBr { CO m_O; S07() { m_p = &m_O; } }; // W a base's, not declared
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm_O' ends before 'm_p' when their object is destroyed, since it is made after it,{{.*}}'m_p' is in a base, which is made before: declare the destructor of the base DMibEndReadsNothing if it reads nothing through it, or move 'm_O' to a base declared before that one, or keep in it only what ends no earlier than it
struct S08 { TB11<int> m_E; int m_O; void f() { m_E.m_p = &m_O; } }; // C a template's
void s09() { B01 E; CO O; E.m_p = &O; } // C locals
void s10() { CBr E; CO O; E.m_p = &O; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
// The word on a later declaration only is no answer, and through a pointer or an owner, of a class that can be derived from, a virtual
// destructor's word is that of one body (R334).
#include "malterlib-concurrency.h"
namespace NOwned { template <typename t_CType> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(TCUniquePointer &&_Other) noexcept; ~TCUniquePointer(); TCUniquePointer &operator = (TCUniquePointer &&_Other) noexcept; DMibReturnsPart() t_CType *f_Get() const noexcept; DMibReturnsPart() t_CType *operator -> () const noexcept; DMibOwnedPart t_CType *m_pObject; }; }
struct V0 { ~V0(); CO *m_p; }; struct V1 { N virtual ~V1(); CO *m_p; }; struct V2 final { N virtual ~V2(); CO *m_p; }; struct V3 { N ~V3(); CO *m_p; }; struct V4 : V1 { N ~V4(); }; struct V5 { N virtual ~V5() final; CO *m_p; }; struct V6 { virtual ~V6() = default; CO *m_p; }; struct V7 : V1 {};
template <typename T> struct TH { T m_v; };
struct M1 { ~M1(); CO *m_p; }; N M1::~M1() {}
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '~M1' is declared to read nothing through what its object refers to (DMibEndReadsNothing) here,{{.*}}
struct M2 { N ~M2(); CO *m_p; }; M2::~M2() {}
struct M3 { ~M3(); CO *m_p; };
struct a00 { V0 m_h; CO m_O; void f() { m_h.m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a01 { V1 m_h; CO m_O; void f() { m_h.m_p = &m_O; } }; // C by value
struct a02 { NOwned::TCUniquePointer<V1> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // W an owner
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a03 { NOwned::TCUniquePointer<V2> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // C final
struct a04 { NOwned::TCUniquePointer<V3> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // C not virtual
struct a05 { NOwned::TCUniquePointer<V4> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // W virtual by its base
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a06 { NOwned::TCUniquePointer<V5> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // C the destructor is final
struct a07 { NOwned::TCUniquePointer<V6> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // C the row: defaulted
struct a08 { NOwned::TCUniquePointer<V7> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // W the word on the base only
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a09 { V4 m_h; CO m_O; void f() { m_h.m_p = &m_O; } }; // C
struct a10 { V1 m_h[2]; CO m_O; void f() { m_h[1].m_p = &m_O; } }; // C elements
struct a11 { TH<V1> m_h; CO m_O; void f() { m_h.m_v.m_p = &m_O; } }; // C
struct a12 { TH<NOwned::TCUniquePointer<V1>> m_h; CO m_O; void f() { m_h.m_v->m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a13 { NMib::NStorage::TCSharedPointer<V1> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct HO { DMibOwnedPart V1 *m_q; ~HO(); }; struct a14 { HO m_h; CO m_O; void f() { m_h.m_q->m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a15 { V7 m_h; CO m_O; void f() { m_h.m_p = &m_O; } }; // C
struct b01 { M1 m_h; CO m_O; void f() { m_h.m_p = &m_O; } }; // W the word on a later declaration
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct b02 { M2 m_h; CO m_O; void f() { m_h.m_p = &m_O; } }; // C
struct b03 { M3 m_h; CO m_O; void f() { m_h.m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
template <typename t> struct DMibEntryContainer(t) TCDec { ~TCDec(); void f_Add(DMibKeepsArgument t const &_v); DMibReturnsPart() t &f_Get(); t *m_p; };
struct a16 { TCDec<V1> m_h; CO m_O; void f() { m_h.f_Get().m_p = &m_O; } }; // ? a declared container
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a17 { NMib::NContainer::TCVector<V1> m_h; CO m_O; void f() { m_h[0].m_p = &m_O; } }; // C a collection's elements
struct a18 { NMib::NContainer::TCVector<NOwned::TCUniquePointer<V1>> m_h; CO m_O; void f() { m_h[0]->m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
void d01() { NOwned::TCUniquePointer<V1> h; CO O; h->m_p = &O; } // W a local owner
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'O' ends with its scope, but what refers to it is kept here {{.*}}
void d02() { V1 h; CO O; h.m_p = &O; } // C
void d03() { NOwned::TCUniquePointer<V2> h; CO O; h->m_p = &O; } // C
struct V8 final : V1 {}; struct V9 : V7 {}; struct VA : V6, V3 {};
struct a19 { NOwned::TCUniquePointer<V8> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // C final over a base with the word
struct a20 { NOwned::TCUniquePointer<V9> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // W two bases up
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a21 { NOwned::TCUniquePointer<VA> m_h; CO m_O; void f() { m_h->V3::m_p = &m_O; } }; // C the word on one that isn't virtual
struct a22 { NOwned::TCUniquePointer<V8> m_h; CO m_O; void f() { V1 &r = *m_h.f_Get(); r.m_p = &m_O; } }; // C through a base of a final one
struct a23 { NOwned::TCUniquePointer<V7> m_h; CO m_O; void f() { V1 &r = *m_h.f_Get(); r.m_p = &m_O; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
struct a24 { NOwned::TCUniquePointer<V0> m_h; CO m_O; void f() { m_h->m_p = &m_O; } }; // W no word
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_O' ends before 'm_h' when their object is destroyed, since it is made after it,{{.*}}
