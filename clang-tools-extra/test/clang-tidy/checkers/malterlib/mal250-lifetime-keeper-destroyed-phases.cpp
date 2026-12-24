// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// The same where the closure uses a collection in a phase: which local holds a closure and whether it stays there are two answers.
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
void a00() { CLock L; XNo B; B.f_Set(USE); } // W known false until 7.2.1g: no destructor written anywhere (CFo is a function object)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a01() { CLock L; XHm B; B.f_Set(USE); } // W a member that writes one
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a02() { CLock L; XHb B; B.f_Set(USE); } // W a member of a member
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a03() { CLock L; XBB B; B.f_Set(USE); } // W a base
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a04() { CLock L; XMB B; B.f_Set(USE); } // W a base of a member
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a05() { CLock L; XAr B; B.f_Set(USE); } // W an array of such
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a06() { CLock L; XFi B; B.f_Set(USE); } // W a final class
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a07() { CLock L; XDf B; B.f_Set(USE); } // W a defaulted one over a member that writes one
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a08() { CLock L; XDo B; B.f_Set(USE); } // W defaulted out of the class
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a09() { CLock L; XT<CHan> B; B.f_Set(USE); } // W a template with a type that has one
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a10() { CLock L; XT<int> B; B.f_Set(USE); } // W known false until 7.2.1g: the same with an int
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a11() { CLock L; XT<XHm> B; B.f_Set(USE); } // W a template, deeper
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a12() { CLock L; XTd<int> B; B.f_Set(USE); } // W a template that writes one
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a13() { CLock L; XTb<CHan> B; B.f_Set(USE); } // W a base that is the parameter
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a14() { CLock L; XTb<XNo> B; B.f_Set(USE); } // W known false until 7.2.1g: the same without
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a15() { CLock L; XVb B; B.f_Set(USE); } // W a virtual base
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a16() { CLock L; XU B; B.f_Set(USE); } // W a union that writes one
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a17() { CLock L; XUm B; B.f_Set(USE); } // W a member union
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a18() { CLock L; XPo B; B.f_Set(USE); } // W known false until 7.2.1g: a virtual defaulted one, the object itself
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a19() { CLock L; XVt B; B.f_Set(USE); } // W a virtual one
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a21() { CLock L; XCo B; B.f_Set(USE); } // W a call operator and a written destructor, by its function
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a22() { CLock L; XCm B; B.f_Set(USE); } // W a member with both
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a23() { CLock L; XCb B; B.f_Set(USE); } // W a base with both
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a24() { CLock L; XOw B; B.f_Set(USE); } // W an owner of one without
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b01() { CLock L; XCo B(USE); } // W a call operator and a written destructor, by its constructor
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b02() { CLock L; XCm B(USE); } // W a member with both, by the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b03() { CLock L; XCb B(USE); } // W a base with both, inherited constructor
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b04() { CLock L; CFo f = USE; } // ? a function object declared after what it captures
void b05() { CLock L; CFo f(USE); } // ? the same, a constructor
void b06() { CFo f; CLock L; f = USE; } // W declared before: it ends after
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what refers to it is kept here {{.*}}
void b07() { int L = 0; CFo f = [&] { ++L; }; } // ? a number, after
void b08() { CFo f; int L = 0; f = [&] { ++L; }; } // W a number, before
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what refers to it is kept here {{.*}}
void b09() { CLock L; XHm B(USE); } // W a member that writes one, by the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b10() { CLock L; XPl B(USE); } // W known false until 7.2.1g: by a constructor, none written
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b11() { CLock L; XD B(USE); } // W an inherited constructor, a written one around
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b12() { CLock L; XHm B{USE}; } // W in braces
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b13() { CLock L; XHm B = XHm(USE); } // W a copy of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c01() { CLock L; NOw::TCUniquePointer<XPo> p(new XPoD); p->f_Set(USE); } // W an owner of a derived class that writes one
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c02() { CLock L; TCSharedPointer<XPo> p(new XPoD); p->f_Set(USE); } // W the same, shared (reported as on the pushed head until the only-owner proof: R234)
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void c03() { CLock L; XPoD B; XPo &r = B; r.f_Set(USE); } // W by a base reference
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c04() { CLock L; XPoD B; XPo *p = &B; p->f_Set(USE); } // W by a base pointer
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c05() { CLock L; NOw::TCUniquePointer<XHm> p(new XHm); p->f_Set(USE); } // W an owner of one whose member writes it
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c06() { CLock L; NOw::TCUniquePointer<XNo> p(new XNo); p->f_Set(USE); } // C an owner of one that writes none
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c07() { CLock L; XHm B[2]; B[1].f_Set(USE); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c08() { CLock L; XHm B; auto &r = B; r.f_Set(USE); } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c09() { CLock L; XDi B; B.m_x.f_Set(USE); } // W a member, a destructor around it
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c10() { CLock L; auto F = USE; XHm B; B.f_Set(F); } // W the closure named
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c11() { CLock L; auto F = USE; XHm B(F); } // W the closure named, by the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c12() { CLock L; XHm B; [&] { B.f_Set(USE); }(); } // W in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c13() { CLock L; auto &&B = XHm(USE); (void)B; } // W a temporary kept by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d01() { CLock L; XNo B; B.f_Set(USE); B.f_Give(); } // W? an undeclared function of it, called after
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d02() { CLock L; XNo B; B.f_Set(USE); B.f_GiveC(); } // W? the same, const
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d03() { CLock L; XNo B; B.f_Set(USE); B.f_To(g_o); } // W the same, given a global
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d04() { CLock L; XNo B(USE); B.f_Give(); } // W? by the constructor, an undeclared function called
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void e01() { int L = 0; XVw B; B.f_Set(L); } // W? a view kept, a written destructor
void e02() { int L = 0; XVn B; B.f_Set(L); } // C a view kept, none written
void e03() { int L = 0; XVm B; B.f_Set(L); } // W? a view kept, a member writes one
void e04() { int L = 0; XVw B(L); } // W? a view kept, by the constructor
void e05() { XVw B; int L = 0; B.f_Set(L); } // W a view kept by what ends after it
#include "malterlib-runs-in-place.h"
struct CMp { void f_Clear(); int m_n; }; struct CAc : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> mp_M; NMib::NContainer::TCMap<int, int> mp_O; bool m_b;
	DMibActorPhase(Destroy) void p01() { XNo B; B.f_Set([&] { mp_M.f_Clear(); }); } // ? phase unnamed-fn none
	void q02() { XNo B; B.f_Set([&] { mp_M.f_Clear(); }); } // ? ordinary unnamed-fn none
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p03() { XDo B; B.f_Set([&] { mp_M.f_Clear(); }); } // ? phase unnamed-fn own
	void q04() { XDo B; B.f_Set([&] { mp_M.f_Clear(); }); } // ? ordinary unnamed-fn own
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p05() { XHm B; B.f_Set([&] { mp_M.f_Clear(); }); } // ? phase unnamed-fn member
	void q06() { XHm B; B.f_Set([&] { mp_M.f_Clear(); }); } // ? ordinary unnamed-fn member
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p07() { auto F = [&] { mp_M.f_Clear(); }; XNo B; B.f_Set(F); } // ? phase named-fn none
	void q08() { auto F = [&] { mp_M.f_Clear(); }; XNo B; B.f_Set(F); } // ? ordinary named-fn none
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p09() { auto F = [&] { mp_M.f_Clear(); }; XDo B; B.f_Set(F); } // ? phase named-fn own
	void q10() { auto F = [&] { mp_M.f_Clear(); }; XDo B; B.f_Set(F); } // ? ordinary named-fn own
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p11() { auto F = [&] { mp_M.f_Clear(); }; XHm B; B.f_Set(F); } // ? phase named-fn member
	void q12() { auto F = [&] { mp_M.f_Clear(); }; XHm B; B.f_Set(F); } // ? ordinary named-fn member
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p13() { auto F = [&] { mp_M.f_Clear(); }; XNo B; B.f_Set(F); F(); } // ? phase named-fn-called none
	void q14() { auto F = [&] { mp_M.f_Clear(); }; XNo B; B.f_Set(F); F(); } // ? ordinary named-fn-called none
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p15() { auto F = [&] { mp_M.f_Clear(); }; XDo B; B.f_Set(F); F(); } // ? phase named-fn-called own
	void q16() { auto F = [&] { mp_M.f_Clear(); }; XDo B; B.f_Set(F); F(); } // ? ordinary named-fn-called own
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p17() { auto F = [&] { mp_M.f_Clear(); }; XHm B; B.f_Set(F); F(); } // ? phase named-fn-called member
	void q18() { auto F = [&] { mp_M.f_Clear(); }; XHm B; B.f_Set(F); F(); } // ? ordinary named-fn-called member
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p19() { XNo B([&] { mp_M.f_Clear(); }); } // ? phase unnamed-ctor none
	void q20() { XNo B([&] { mp_M.f_Clear(); }); } // ? ordinary unnamed-ctor none
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p21() { XHm B([&] { mp_M.f_Clear(); }); } // ? phase unnamed-ctor member
	void q22() { XHm B([&] { mp_M.f_Clear(); }); } // ? ordinary unnamed-ctor member
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p23() { CFo B([&] { mp_M.f_Clear(); }); } // ? phase unnamed-ctor fo
	void q24() { CFo B([&] { mp_M.f_Clear(); }); } // ? ordinary unnamed-ctor fo
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p25() { auto F = [&] { mp_M.f_Clear(); }; XNo B(F); } // ? phase named-ctor none
	void q26() { auto F = [&] { mp_M.f_Clear(); }; XNo B(F); } // ? ordinary named-ctor none
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p27() { auto F = [&] { mp_M.f_Clear(); }; XHm B(F); } // ? phase named-ctor member
	void q28() { auto F = [&] { mp_M.f_Clear(); }; XHm B(F); } // ? ordinary named-ctor member
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	DMibActorPhase(Destroy) void p29() { auto F = [&] { mp_M.f_Clear(); }; CFo B(F); } // ? phase named-ctor fo
	void q30() { auto F = [&] { mp_M.f_Clear(); }; CFo B(F); } // ? ordinary named-ctor fo
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	CAc() { auto F = [&] { mp_M.f_Clear(); }; XHm B; B.f_Set(F); } // ? constructor named-fn member
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	CAc(int) { auto F = [&] { mp_M.f_Clear(); }; XNo B; B.f_Set(F); } // ? constructor named-fn none
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
	CAc(char) { XHm B; B.f_Set([&] { mp_M.f_Clear(); }); } // W known false until 7.2.1g: constructor unnamed-fn member
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	CAc(long) { XNo B; B.f_Set([&] { mp_M.f_Clear(); }); } // W known false until 7.2.1g: constructor unnamed-fn none
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without th{{.*}}
	CAc(short) { auto F = [&] { mp_M.f_Clear(); }; XHm B(F); } // ? constructor named-ctor member
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_M' is declared to lose entries only in Destroy, but it l{{.*}}
};
