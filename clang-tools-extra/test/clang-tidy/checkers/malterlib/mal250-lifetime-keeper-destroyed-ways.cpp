// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// Named, by a reference, converted, by a constructor: each form of the parameter with and without a destructor.
// (R230, R248: as long as the bodies of a class aren't held to what it keeps, 7.2.1g; given converted or as a copy it is reported without one too. W: reported, C: clean, ?: not judged.)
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
struct W1 { void *m_p; W1(); template <typename F> W1(K F &&_f) { } template <typename F> void f_In(K F &&_f) { }  };
struct W2 { void *m_p; W2(); template <typename F> W2(K F &&_f) { } template <typename F> void f_In(K F &&_f) { } ~W2(); };
struct W3 { CHan m_h; W3(); template <typename F> W3(K F &&_f) { } template <typename F> void f_In(K F &&_f) { }  };
struct W4 { void *m_p; W4(); template <typename F> W4(K F const &_f) { } template <typename F> void f_In(K F const &_f) { }  };
struct W5 { void *m_p; W5(); template <typename F> W5(K F const &_f) { } template <typename F> void f_In(K F const &_f) { } ~W5(); };
struct W6 { CHan m_h; W6(); template <typename F> W6(K F const &_f) { } template <typename F> void f_In(K F const &_f) { }  };
struct W7 { void *m_p; W7(); W7(K CFo const &_f); void f_In(K CFo const &_f);  };
struct W8 { void *m_p; W8(); W8(K CFo const &_f); void f_In(K CFo const &_f); ~W8(); };
struct W9 { CHan m_h; W9(); W9(K CFo const &_f); void f_In(K CFo const &_f);  };
struct W10 { void *m_p; W10(); template <typename F> W10(DMibKeepsCopyOfArgument F const &_f) { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { }  };
struct W11 { void *m_p; W11(); template <typename F> W11(DMibKeepsCopyOfArgument F const &_f) { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { } ~W11(); };
struct W12 { CHan m_h; W12(); template <typename F> W12(DMibKeepsCopyOfArgument F const &_f) { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { }  };
void c1() { CLock L; W1 B(USE); } // ? ctor tr none
void m1() { CLock L; auto F = USE; W1 B; B.f_In(F); } // ? named tr none
void r1() { CLock L; W1 B; auto &q = B; q.f_In(USE); } // W known false until 7.2.1g: by-reference tr none
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u1() { CLock L; W1 B; B.f_In(CFo(USE)); } // W known false until 7.2.1g: converted tr none
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c2() { CLock L; W2 B(USE); } // ? ctor tr decl
void m2() { CLock L; auto F = USE; W2 B; B.f_In(F); } // ? named tr decl
void r2() { CLock L; W2 B; auto &q = B; q.f_In(USE); } // ? by-reference tr decl
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u2() { CLock L; W2 B; B.f_In(CFo(USE)); } // ? converted tr decl
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c3() { CLock L; W3 B(USE); } // ? ctor tr member
void m3() { CLock L; auto F = USE; W3 B; B.f_In(F); } // ? named tr member
void r3() { CLock L; W3 B; auto &q = B; q.f_In(USE); } // ? by-reference tr member
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u3() { CLock L; W3 B; B.f_In(CFo(USE)); } // ? converted tr member
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c4() { CLock L; W4 B(USE); } // ? ctor tc none
void m4() { CLock L; auto F = USE; W4 B; B.f_In(F); } // ? named tc none
void r4() { CLock L; W4 B; auto &q = B; q.f_In(USE); } // W known false until 7.2.1g: by-reference tc none
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u4() { CLock L; W4 B; B.f_In(CFo(USE)); } // W known false until 7.2.1g: converted tc none
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c5() { CLock L; W5 B(USE); } // ? ctor tc decl
void m5() { CLock L; auto F = USE; W5 B; B.f_In(F); } // ? named tc decl
void r5() { CLock L; W5 B; auto &q = B; q.f_In(USE); } // ? by-reference tc decl
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u5() { CLock L; W5 B; B.f_In(CFo(USE)); } // ? converted tc decl
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c6() { CLock L; W6 B(USE); } // ? ctor tc member
void m6() { CLock L; auto F = USE; W6 B; B.f_In(F); } // ? named tc member
void r6() { CLock L; W6 B; auto &q = B; q.f_In(USE); } // ? by-reference tc member
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u6() { CLock L; W6 B; B.f_In(CFo(USE)); } // ? converted tc member
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c7() { CLock L; W7 B(USE); } // W known false until 7.2.1g: ctor fc none
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m7() { CLock L; auto F = USE; W7 B; B.f_In(F); } // W known false until 7.2.1g: named fc none
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void r7() { CLock L; W7 B; auto &q = B; q.f_In(USE); } // W known false until 7.2.1g: by-reference fc none
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u7() { CLock L; W7 B; B.f_In(CFo(USE)); } // W known false until 7.2.1g: converted fc none
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c8() { CLock L; W8 B(USE); } // ? ctor fc decl
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m8() { CLock L; auto F = USE; W8 B; B.f_In(F); } // ? named fc decl
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void r8() { CLock L; W8 B; auto &q = B; q.f_In(USE); } // ? by-reference fc decl
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u8() { CLock L; W8 B; B.f_In(CFo(USE)); } // ? converted fc decl
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c9() { CLock L; W9 B(USE); } // ? ctor fc member
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m9() { CLock L; auto F = USE; W9 B; B.f_In(F); } // ? named fc member
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void r9() { CLock L; W9 B; auto &q = B; q.f_In(USE); } // ? by-reference fc member
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u9() { CLock L; W9 B; B.f_In(CFo(USE)); } // ? converted fc member
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c10() { CLock L; W10 B(USE); } // ? ctor oc none
void m10() { CLock L; auto F = USE; W10 B; B.f_In(F); } // W known false until 7.2.1g: named oc none
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void r10() { CLock L; W10 B; auto &q = B; q.f_In(USE); } // W known false until 7.2.1g: by-reference oc none
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u10() { CLock L; W10 B; B.f_In(CFo(USE)); } // W known false until 7.2.1g: converted oc none
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c11() { CLock L; W11 B(USE); } // ? ctor oc decl
void m11() { CLock L; auto F = USE; W11 B; B.f_In(F); } // ? named oc decl
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void r11() { CLock L; W11 B; auto &q = B; q.f_In(USE); } // ? by-reference oc decl
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u11() { CLock L; W11 B; B.f_In(CFo(USE)); } // ? converted oc decl
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c12() { CLock L; W12 B(USE); } // ? ctor oc member
void m12() { CLock L; auto F = USE; W12 B; B.f_In(F); } // ? named oc member
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void r12() { CLock L; W12 B; auto &q = B; q.f_In(USE); } // ? by-reference oc member
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void u12() { CLock L; W12 B; B.f_In(CFo(USE)); } // ? converted oc member
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
