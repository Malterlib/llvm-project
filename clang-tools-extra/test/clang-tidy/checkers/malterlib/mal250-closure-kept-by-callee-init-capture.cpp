// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs
// An init capture of a closure given at a parameter that is given back (R252, R262).
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
#ifndef DMibSharedPart
#define DMibSharedPart [[clang::annotate("malterlib-shared-part")]]
#define DMibEntryView [[clang::annotate("malterlib-entry-view")]]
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
// CHECK-MESSAGES: :[[@LINE-1]]:187: warning: 'm_f' can refer to what 'SG' is given to keep only as long as the object lives (DMibKeepsArgument), but here i{{.*}}
struct SR { CFn m_f; SR(); SR(K CFn const &_f); void f_Set(K CFn const &_f); ~SR() { m_f(); } }; struct SRd : SR { }; struct SRi : SR { using SR::SR; }; struct SX { CFn m_f; void f_Set(K CFn const &_f); SX(); ~SX(); }; struct SXd : SX { ~SXd() { g_f = m_f; } }; struct SRy { SR m_g; ~SRy() { } }; struct SRz { SR m_g; ~SRz(); };
// CHECK-MESSAGES: :[[@LINE-1]]:253: warning: 'm_f' can refer to what 'SXd' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
struct SBa : CBaD { void f_Set(K CFn const &_f) { m_f = _f; } }; struct SMe { CInD m_h; void f_Set(K CFn const &_f) { m_h.m_f = _f; } }; struct SMu { CInB m_h; void f_Set(K CFn const &_f); }; struct SV0 { CFn m_f; void f_Set(K CFn const &_f); virtual ~SV0() { m_f(); } }; struct SV1 : SV0 { ~SV1() override { g_f = m_f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:316: warning: 'm_f' can refer to what 'SV1' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
template <typename T> struct TG { CFn m_f; void f_Set(K CFn const &_f); ~TG() { g_f = m_f; } }; template <typename T> struct TR { CFn m_f; void f_Set(K CFn const &_f); ~TR() { m_f(); } }; struct SDefl { CFn m_f; void f_Set(K CFn const &_f); ~SDefl(); }; inline SDefl::~SDefl() { g_f = m_f; } struct SLate { CFn m_f; SLate(); void f_Set(K CFn const &_f); ~SLate(); };
// CHECK-MESSAGES: :[[@LINE-1]]:286: warning: 'm_f' can refer to what 'SDefl' is given to keep only as long as the object lives (DMibKeepsArgument), but her{{.*}}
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
#define HOLD CHd B; B.f_Set([&] { M.f_Use(); });
struct CHd { CFn m_f; void f_Set(K CFn const &_f); ~CHd(); }; struct CHg { CFn m_f; void f_Set(K CFn const &_f); ~CHg() { g_f = m_f; } }; template <typename F> DMibRunsGivenFunctionInPlace void fg_Run(F &&_f) { _f(); } template <typename F> void fg_RunU(F &&_f) { _f(); }
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'm_f' can refer to what 'CHg' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
#define RP DMibReturnsPart()
#define FW [[clang::annotate("malterlib-forwards-argument")]]
template <typename F> F &&fg_N1(RP F &&_f) { g_f = CFn(_f); return static_cast<F &&>(_f); } template <typename F> F &&fg_R1(RP F &&_f) { return static_cast<F &&>(_f); }
template <typename F> F const &fg_N2(RP F const &_f) { g_f = CFn(_f); return _f; } template <typename F> F &&fg_FN(FW F &&_f) { g_f = CFn(_f); return static_cast<F &&>(_f); } template <typename F> F fg_V1(RP F _f) { g_f = CFn(_f); return _f; }
template <typename T> void fg_KeepT2(K T const &_t) { g_f = CFn(_t); }
#define U [&] { L.f_Use(); }
struct CO { CLock m_l; CLock *m_p; CLock &f_L(); }; CLock *fg_P(CLock &_l);
void a01() { CLock L; auto k = [&] { fg_N1([p = &L] { p->f_Use(); }); }; k(); } // silent, R262?: an init capture, named around
void a02() { CLock L; auto k = [&] { fg_N1([p = fg_P(L)] { p->f_Use(); }); }; k(); } // by a call
void a03() { CLock L; auto k = [&] { auto *q = &L; fg_N1([p = q] { p->f_Use(); }); }; k(); } // by its own local
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { CLock L; [&] { fg_N1([p = &L] { p->f_Use(); }); }(); } // W on the spot
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a05() { CLock L; [&] { auto *q = &L; fg_N1([p = q] { p->f_Use(); }); }(); } // W on the spot, its own local
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06() { CLock L; fg_N1([p = &L] { p->f_Use(); }); } // W direct
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a07() { CO O; fg_N1([p = &O.m_l] { p->f_Use(); }); } // W a member of a local
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'O' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CLock L; auto &r = L; fg_N1([&r] { r.f_Use(); }); } // W a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { CLock L; [&](this auto &&) { fg_N1(U); }(); } // silent, R264:
void a10() { CLock L; [&](this auto) { fg_N1(U); }(); } // silent, R264: by value
void a11() { CLock A[2]; auto &[x, y] = A; fg_N1([&x] { x.f_Use(); }); } // W a binding
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'A' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { CLock L; auto k = [&] { fg_N1([p = &L, q = 1] { p->f_Use(); }); }; k(); } // silent, R262?: with a number beside
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { CLock L; if (auto *p = &L) fg_N1([p] { p->f_Use(); }); } // W a condition's variable
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { CLock L; [&] { [p = &L] { fg_N1([q = p] { q->f_Use(); }); }(); }(); } // W two deep, init captures
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a15() { CLock L; [&, m = &L] { fg_N1([m] { m->f_Use(); }); }(); } // W the closure's own init capture
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void a16() { CLock L; [&, m = &L] { fg_N1([&] { m->f_Use(); }); }(); } // W by reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 'm' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
