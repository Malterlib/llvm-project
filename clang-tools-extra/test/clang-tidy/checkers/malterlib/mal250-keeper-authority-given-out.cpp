// RUN: %check_clang_tidy -check-suffixes=OFF -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -check-suffixes=ON -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// R249: a local keeper whose own function or destructor gives the closure out, in a constructor, a destructor and a phase function. W: reported, ?: not judged.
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
// CHECK-MESSAGES-ON: :[[@LINE-1]]:187: warning: 'm_f' can refer to what 'SG' is given to keep only as long as the object lives (DMibKeepsArgume{{.*}}
struct SR { CFn m_f; SR(); SR(K CFn const &_f); void f_Set(K CFn const &_f); ~SR() { m_f(); } }; struct SRd : SR { }; struct SRi : SR { using SR::SR; }; struct SX { CFn m_f; void f_Set(K CFn const &_f); SX(); ~SX(); }; struct SXd : SX { ~SXd() { g_f = m_f; } }; struct SRy { SR m_g; ~SRy() { } }; struct SRz { SR m_g; ~SRz(); };
// CHECK-MESSAGES-ON: :[[@LINE-1]]:253: warning: 'm_f' can refer to what 'SXd' is given to keep only as long as the object lives (DMibKeepsArgum{{.*}}
struct SBa : CBaD { void f_Set(K CFn const &_f) { m_f = _f; } }; struct SMe { CInD m_h; void f_Set(K CFn const &_f) { m_h.m_f = _f; } }; struct SMu { CInB m_h; void f_Set(K CFn const &_f); }; struct SV0 { CFn m_f; void f_Set(K CFn const &_f); virtual ~SV0() { m_f(); } }; struct SV1 : SV0 { ~SV1() override { g_f = m_f; } };
// CHECK-MESSAGES-ON: :[[@LINE-1]]:316: warning: 'm_f' can refer to what 'SV1' is given to keep only as long as the object lives (DMibKeepsArgum{{.*}}
template <typename T> struct TG { CFn m_f; void f_Set(K CFn const &_f); ~TG() { g_f = m_f; } }; template <typename T> struct TR { CFn m_f; void f_Set(K CFn const &_f); ~TR() { m_f(); } }; struct SDefl { CFn m_f; void f_Set(K CFn const &_f); ~SDefl(); }; inline SDefl::~SDefl() { g_f = m_f; } struct SLate { CFn m_f; SLate(); void f_Set(K CFn const &_f); ~SLate(); };
// CHECK-MESSAGES-ON: :[[@LINE-1]]:286: warning: 'm_f' can refer to what 'SDefl' is given to keep only as long as the object lives (DMibKeepsArg{{.*}}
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
#include "malterlib-runs-in-place.h"
struct CMp { void f_Clear(); int m_n; }; 
struct NG { void *m_p; void f_Set(K CFo const &_f) { g_o = _f; } template <typename F> void f_It(K F &&_f) { g_o = CFo(_f); } }; struct NK { void *m_p; void f_Set(K CFo const &_f); void f_Run(); template <typename F> void f_It(K F &&_f) { fg_CF(&m_p, sizeof(_f)); } }; struct NDg { CFo m_f; void f_Set(K CFo const &_f) { m_f = _f; } ~NDg() { g_o = m_f; } };
// CHECK-MESSAGES-ON: :[[@LINE-1]]:349: warning: 'm_f' can refer to what 'NDg' is given to keep only as long as the object lives (DMibKeepsArgum{{.*}}
struct CAd : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> mp_M; NMib::NContainer::TCMap<int, int> mp_O; bool m_b;
	CAd(int) { NK B; B.f_Set([&] { mp_M.f_Clear(); }); } // W known false until 7.2.1g: constructor, only kept
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:33: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:33: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
	CAd(char) { NG B; B.f_Set([&] { mp_M.f_Clear(); }); } // W constructor, the function gives it out
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:34: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:34: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
	CAd(long) { NDg B; B.f_Set([&] { mp_M.f_Clear(); }); } // W constructor, the destructor gives it out
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
	CAd(short) { NK B; B.f_Set([&] { mp_M.f_Clear(); }); B.f_Run(); } // W known false until 7.2.1g: constructor, run
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:35: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
	CAd(float) { NG B; B.f_It([&] { mp_M.f_Clear(); }); } // W constructor, itself, given out
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:34: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:34: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
	CAd(double) { g_o = CFo([&] { mp_M.f_Clear(); }); } // W constructor, a global directly
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:32: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:32: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
	CAd(bool) { auto F = [&] { mp_M.f_Clear(); }; NG B; B.f_Set(F); } // W constructor, named
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:29: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:29: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
	DMibActorPhase(Destroy) void p1() { NK B; B.f_Set([&] { mp_M.f_Clear(); }); } // ? phase, only kept
	DMibActorPhase(Destroy) void p2() { NG B; B.f_Set([&] { mp_M.f_Clear(); }); } // W known miss of every head: phase, the function gives it out
	DMibActorPhase(Destroy) void p3() { NDg B; B.f_Set([&] { mp_M.f_Clear(); }); } // W known miss of every head: phase, the destructor gives it out
	DMibActorPhase(Destroy) void p4() { auto F = [&] { mp_M.f_Clear(); }; NG B; B.f_Set(F); } // W known miss of every head: phase, named
	DMibActorPhase(Destroy) void p5() { g_o = CFo([&] { mp_M.f_Clear(); }); } // W known miss of every head: phase, a global directly
	~CAd() { NG B; B.f_Set([&] { mp_M.f_Clear(); }); } // W destructor, the function gives it out
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:31: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:31: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
	void q1() { NK B; B.f_Set([&] { mp_M.f_Clear(); }); } // W ordinary
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:34: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-2]]:34: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' {{.*}}
};
