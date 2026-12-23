// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// R248 (a): the forms of giving a closure to a local holder that writes no destructor.
// (what the programs share)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#define DMibEntryView [[clang::annotate("malterlib-entry-view")]]
#endif
#ifndef DMibKeepsCopyOfArgument
#define DMibKeepsCopyOfArgument
#endif
#define K DMibKeepsArgument
struct CLock { CLock(); CLock(CLock const &); ~CLock(); void f_Use() const; int m_n; }; extern bool g_b; void fg_May();
struct CFn { CFn(); template <typename F> CFn(K F const &_f) : m_p(new F(_f)) {} CFn(CFn const &); CFn &operator = (CFn const &); ~CFn(); void operator () () const; void *m_p; }; inline CFn g_f;
struct CPar { CFn m_f; }; inline CPar g_P; inline CPar *g_pP; struct CPair { CPar m_P; int m_n; }; inline CPair g_S;
struct CHan { void *m_pStore; CHan(); CHan(CHan const &); ~CHan(); void f_Add(K CPar const &_p); void f_Fn(K CFn const &_f); void f_Ptr(K CLock const *_p); void f_Ref(K CLock const &_p); DMibReplacesHeldValue void f_Clear(); };
struct CRaw { CLock const *m_p = nullptr; void f_Set(K CLock const *_p) { m_p = _p; } }; struct CRawD : CRaw { ~CRawD(); }; struct CHasFn { int m_n; CPar m_P; }; struct CBaseH : CHan { };
template <typename T> struct TV { TV(); TV(TV const &); ~TV(); void f_Insert(K T const &_v); T &operator [] (int); }; using NMib::NContainer::TCVector; template <typename T> struct TUq { TUq(); TUq(T *_p); TUq(TUq &&); ~TUq(); T *operator -> () const; T &operator * () const; DMibOwnedPart T *m_p; };
CLock &fg_Und(CLock &_r); CLock const *fg_UndP(CLock const &_r); CLock &fg_Any(); CLock const *fg_Part(DMibReturnsPart() CLock const &_r); CPar fg_MakeP(DMibReturnsPart() CFn const &_f); CPar fg_MakeU(CFn const &_f);
#define USE [&] { L.f_Use(); }
using NMib::NStorage::TCSharedPointer; namespace NOw { template <typename T> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(T *_p); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); T *operator -> () const; T &operator * () const; }; }
void fg_CF(void *_p, unsigned long _n); struct CFo { CFo(); template <typename F> CFo(K F const &_f) { fg_CF(m_a, sizeof(_f)); } CFo(CFo const &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; explicit operator bool () const; DMibReplacesHeldValue void f_Clear(); CFo f_Same() const; alignas(8) unsigned char m_a[32]; }; inline CFo g_o;
struct CSinkN { int n; CSinkN(K CFn const &_f); CSinkN(K CFo const &_f); void f() const; }; struct CReadN { int n; CReadN(CFn const &_f); }; void fg_KeepFn(K CFn const &_f); void fg_LookFn(CFn const &_f); int fg_NumFn(CFn const &_f); void fg_KeepBl(K void (^_b)()); extern int g_n; inline CFn g_af[4];
struct CIn { CFn m_f; void f_Give() { g_f = m_f; } void f_GiveC() const { g_f = m_f; } void f_Uns(); void f_UnsC() const; int f_GiveN() { g_f = m_f; return 1; } void f_Run() { m_f(); } CFn f_Get() const; CFn const &f_Ref() const; operator bool () const; DMibReplacesHeldValue void f_Clear(); int f_N() const; void operator () () { g_f = m_f; } };
struct CInO { CFo m_o; CFo f_Get() const; }; struct CInD { CFn m_f; ~CInD() { g_f = m_f; } }; struct CInB { CFn m_f; ~CInB(); }; struct CBaD { CFn m_f; ~CBaD() { g_f = m_f; } void f_Give() { g_f = m_f; } }; struct CGi { CFn m_f; void f_Give() { g_f = m_f; } };
struct SG { CFn m_f; SG(); template <typename F> SG(K F const &_f, int) : m_f(_f) { } SG(K CFn const &_f); void f_Set(K CFn const &_f); void operator << (K CFn const &_f); ~SG() { g_f = m_f; } }; struct SGd : SG { }; struct SGm { SG m_g; }; struct SGi : SG { using SG::SG; }; struct SGy { SG m_g; ~SGy() { } };
// CHECK-MESSAGES: :[[@LINE-1]]:187: warning: 'm_f' can refer to what 'SG' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct SR { CFn m_f; SR(); SR(K CFn const &_f); void f_Set(K CFn const &_f); ~SR() { m_f(); } }; struct SRd : SR { }; struct SRi : SR { using SR::SR; }; struct SX { CFn m_f; void f_Set(K CFn const &_f); SX(); ~SX(); }; struct SXd : SX { ~SXd() { g_f = m_f; } }; struct SRy { SR m_g; ~SRy() { } }; struct SRz { SR m_g; ~SRz(); };
// CHECK-MESSAGES: :[[@LINE-1]]:253: warning: 'm_f' can refer to what 'SXd' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct SBa : CBaD { void f_Set(K CFn const &_f) { m_f = _f; } }; struct SMe { CInD m_h; void f_Set(K CFn const &_f) { m_h.m_f = _f; } }; struct SMu { CInB m_h; void f_Set(K CFn const &_f); }; struct SV0 { CFn m_f; void f_Set(K CFn const &_f); virtual ~SV0() { m_f(); } }; struct SV1 : SV0 { ~SV1() override { g_f = m_f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:316: warning: 'm_f' can refer to what 'SV1' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
template <typename T> struct TG { CFn m_f; void f_Set(K CFn const &_f); ~TG() { g_f = m_f; } }; template <typename T> struct TR { CFn m_f; void f_Set(K CFn const &_f); ~TR() { m_f(); } }; struct SDefl { CFn m_f; void f_Set(K CFn const &_f); ~SDefl(); }; inline SDefl::~SDefl() { g_f = m_f; } struct SLate { CFn m_f; SLate(); void f_Set(K CFn const &_f); ~SLate(); };
// CHECK-MESSAGES: :[[@LINE-1]]:286: warning: 'm_f' can refer to what 'SDefl' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
SG &fg_SG(DMibReturnsPart() SG &_r);
struct CCl { CFo m_f; void f_Set(K CFo const &_f) { m_f = _f; } }; // no destructor of its own; a member function object's
struct XPl { int m_n = 0; void *m_a[4]; void f_Set(K CFo const &_f); XPl(); XPl(K CFo const &_f); XPl(XPl const &); void f_Give(); void f_GiveC() const; void f_Look(); };
struct XD : XPl { ~XD(); XD(); using XPl::XPl; }; struct XDi { XPl m_x; ~XDi(); }; struct XBm { CLock m_l; }; struct XHm { CHan m_h; void f_Set(K CFo const &_f); XHm(); XHm(K CFo const &_f); }; struct XHb { XHm m_x; void f_Set(K CFo const &_f); }; struct XBB : CHan { void f_Set(K CFo const &_f); }; struct XMB { XBB m_b; void f_Set(K CFo const &_f); };
struct XAr { CHan m_a[2]; void f_Set(K CFo const &_f); }; struct XFi final { CFo m_f; void f_Set(K CFo const &_f); ~XFi(); }; struct XDf { CHan m_h; void f_Set(K CFo const &_f); ~XDf() = default; }; struct XDo { void *m_p; void f_Set(K CFo const &_f); ~XDo(); }; inline XDo::~XDo() = default;
template <typename T> struct XT { T m_t; void f_Set(K CFo const &_f); XT(); }; template <typename T> struct XTd { T m_t; void f_Set(K CFo const &_f); XTd(); ~XTd() { fg_May(); } }; template <typename T> struct XTb : T { void f_Set(K CFo const &_f); XTb(); };
struct XVb : virtual CHan { void f_Set(K CFo const &_f); }; union XU { void *m_p; int m_n; void f_Set(K CFo const &_f); XU(); ~XU(); }; struct XUm { XU m_u; void f_Set(K CFo const &_f); XUm(); ~XUm() = default; };
struct XPo { void *m_p; void f_Set(K CFo const &_f); virtual ~XPo() = default; }; struct XPoD : XPo { ~XPoD() override; }; struct XVt { void *m_p; void f_Set(K CFo const &_f); virtual void f(); virtual ~XVt(); };
struct XCo { CFo m_f; void *m_q; XCo(); XCo(K CFo const &_f); void f_Set(K CFo const &_f); void operator () () const; ~XCo(); }; struct XCm { XCo m_c; void f_Set(K CFo const &_f); XCm(); XCm(K CFo const &_f); }; struct XCb : XCo { void f_Set(K CFo const &_f); using XCo::XCo; };
struct XNo { void *m_p; void f_Set(K CFo const &_f); XNo(); XNo(K CFo const &_f); void f_Give(); void f_GiveC() const; void f_To(CFo &_o); }; struct XOw { TUq<XNo> m_u; void f_Set(K CFo const &_f); }; struct XPr { private: ~XPr(); public: XPr(); static void fs_M(XPr *); void f_Set(K CFo const &_f); };
struct XVw { int const *m_p = nullptr; void f_Set(K int const &_r); XVw(); XVw(K int const &_r); ~XVw(); }; struct XVn { int const *m_p = nullptr; void f_Set(K int const &_r); }; struct XVm { XVw m_v; void f_Set(K int const &_r); };
#ifndef DMibKeepsCopyOfArgument
#define DMibKeepsCopyOfArgument [[clang::annotate("malterlib-keeps-copy-of-argument")]]
#endif
#define KC DMibKeepsCopyOfArgument
struct FK { void *m_p; FK(); template <typename F> FK(K F const &_f) { fg_CF(&m_p, sizeof(_f)); } FK(FK const &); FK &operator = (FK const &); ~FK(); void operator () () const; };
struct FC { void *m_p; FC(); template <typename F> FC(KC F const &_f) { fg_CF(&m_p, sizeof(_f)); } FC(FC const &); FC &operator = (FC const &); ~FC(); void operator () () const; };
struct FU { void *m_p; FU(); template <typename F> FU(F const &_f) { fg_CF(&m_p, sizeof(_f)); } FU(FU const &); FU &operator = (FU const &); ~FU(); void operator () () const; };
inline FK g_fk; inline FC g_fc; inline FU g_fu;
template <typename X> struct HK { X m_f; HK(); HK(HK const &); ~HK(); void f_Set(K X const &_f); void f_SetC(KC X const &_f); void f_SetV(K X _f); void f_Give(); };
template <typename X> struct HN { X m_f; void f_Set(K X const &_f); void f_Give(); void f_GiveK(K int const &_n); void f_Two(K X const &_f); int f_Num() const; };
struct GI { void *m_p; ~GI(); template <typename F> void f_In(K F &&_f) { fg_CF(&m_p, sizeof(_f)); } template <typename F> GI &f_Chain(K F &&_f) { fg_CF(&m_p, sizeof(_f)); return *this; } void f_Give(); };
struct GN { void *m_p; template <typename F> void f_In(K F &&_f) { fg_CF(&m_p, sizeof(_f)); } void f_Give(); template <typename F> void f_InC(KC F &&_f) { fg_CF(&m_p, sizeof(_f)); } void f_GiveK(K int const &_n); };
struct GNo { GN m_g; GN m_h; ~GNo(); }; struct GNp { GN m_g; };
struct M1 { void *m_p; template <typename F> void f_InC(KC F &&_f) { fg_CF(&m_p, sizeof(_f)); } void f_InF(K CFn const &_f); void f_Num(K int const &_n); void f_NumC(KC int const &_n); void f_Name(int _n, K CLock const *_p); void f_Give(); void f_GiveTo(K CFn &_o); static void fs_K(K int const &_n); template <typename F> void f_Too(K F &&_f) { fg_CF(&m_p, sizeof(_f)); } };
struct C1 { void *m_p; template <typename F> void f_InC(KC F &&_f) { fg_CF(&m_p, sizeof(_f)); } void f_InF(K CFn const &_f); template <typename F> C1 &f_Ch(KC F &&_f) { fg_CF(&m_p, sizeof(_f)); return *this; } template <typename F> void f_It(K F &&_f) { fg_CF(&m_p, sizeof(_f)); } void f_Give(); template <typename F> C1 &operator += (KC F &&_f) { fg_CF(&m_p, sizeof(_f)); return *this; } template <typename F> int f_InN(KC F &&_f, int _n) { return sizeof(_f); } int f_Num(K int const &_n); };
struct C2 { void *m_p; template <typename F> void f_InC(KC F &&_f) { fg_CF(&m_p, sizeof(_f)); g_q = m_p; } static inline void *g_q; }; struct D1 { void *m_p; ~D1(); template <typename F> void f_InC(KC F &&_f) { fg_CF(&m_p, sizeof(_f)); } };
struct N1 { void *m_p; N1(); N1(K CFn const &_f); template <typename F> N1(KC F &&_f, int) { fg_CF(&m_p, sizeof(_f)); } void f_Set(K CFn const &_f); void f_Give(); }; struct NM { N1 m_n; }; struct NG { void *m_p; NG(K CFn const &_f) { fg_CF(&m_p, 8); g_f = _f; } void f_Set(K CFn const &_f) { g_f = _f; } NG(); template <typename F> NG(KC F &&_f, int) { g_f = CFn(_f); } };
template <typename T> struct NT { T m_t; void f_Set(K CFn const &_f); }; struct NV { void *m_p; void f_Set(K CFn _f); void f_SetR(K CFn &&_f); };
void a01() { CLock L; N1 B(USE); } // ? constructor, converted
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a02() { CLock L; N1 B(USE, 1); } // ? constructor, a copy
void a03() { CLock L; N1 B = CFn(USE); } // ? constructor, converted, =
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a04() { CLock L; N1 B{USE}; } // ? braces
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a05() { CLock L; NG B(USE); } // W constructor, its body gives it out
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a06() { CLock L; NG B(USE, 1); } // W known miss of every head: constructor of a copy, its body gives it out
void a07() { CLock L; NG B; B.f_Set(USE); } // W function, its body gives it out
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a08() { CLock L; NM B; B.m_n.f_Set(USE); } // ? a member
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a09() { CLock L; N1 B[2]; B[1].f_Set(USE); } // ? an element
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a10() { CLock L; NV B; B.f_Set(USE); } // ? by value
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a11() { CLock L; NV B; B.f_SetR(USE); } // ? by rvalue
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a12() { CLock L; CFn f = USE; N1 B; B.f_Set(f); } // ? a named function object
void a13() { CLock L; N1 B; B.f_Set(CFn(USE)); } // ? explicit
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a14() { CLock L; N1 B(USE); B.f_Give(); } // W constructor, called after
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a15() { CLock L; TUq<N1> B; B->f_Set(USE); } // ? by an owner
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:43: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void a16() { N1 B; B.f_Set([] { }); } // C captures nothing
void a17() { int n = 0; N1 B; B.f_Set([&] { ++n; }); } // ? captures a number
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'n' ends with its scope, but a view of it (its address, a re{{.*}}
void a18() { CLock L; NT<int> B; B.f_Set(USE); } // ? a template
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a19(CLock &_l) { N1 B; B.f_Set([&] { _l.f_Use(); }); } // ? captures what a reference parameter refers to
void a20(CLock _l) { N1 B; B.f_Set([&] { _l.f_Use(); }); } // ? captures a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: '_l' ends with its scope, but a view of it (its address, a r{{.*}}
void a21() { CLock L; N1().f_Set(USE); } // ? a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a22() { CLock L; NG().f_Set(USE); } // W a temporary, its body
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
