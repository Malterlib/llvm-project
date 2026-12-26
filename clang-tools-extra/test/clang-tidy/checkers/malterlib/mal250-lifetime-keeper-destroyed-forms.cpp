// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// Each form of the keeping parameter by each destructor: given the closure itself it stays, whatever the destructor.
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
struct T1 { CFo m_f; T1(); T1(T1 const &);  template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T2 { CFo m_f; T2(); T2(T2 const &);  template <typename F> void f_In(K F &&_f) {  } };
struct T3 { CFn m_f; T3(); T3(T3 const &);  template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T4 { CFn m_f; T4(); T4(T4 const &);  template <typename F> void f_In(K F &&_f) {  } };
struct T5 { void *m_p; T5(); T5(T5 const &);  template <typename F> void f_In(K F &&_f) {  } };
struct T6 { void *m_p; T6(); T6(T6 const &);  template <typename F> void f_In(K F &&_f) {  } };
struct T7 { CFn m_f; int m_i; T7(); T7(T7 const &);  template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T8 { CFn m_f; int m_i; T8(); T8(T8 const &);  template <typename F> void f_In(K F &&_f) {  } };
struct T9 { CFo m_f; T9(); T9(T9 const &); ~T9(); template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T10 { CFo m_f; T10(); T10(T10 const &); ~T10(); template <typename F> void f_In(K F &&_f) {  } };
struct T11 { CFn m_f; T11(); T11(T11 const &); ~T11(); template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T12 { CFn m_f; T12(); T12(T12 const &); ~T12(); template <typename F> void f_In(K F &&_f) {  } };
struct T13 { void *m_p; T13(); T13(T13 const &); ~T13(); template <typename F> void f_In(K F &&_f) {  } };
struct T14 { void *m_p; T14(); T14(T14 const &); ~T14(); template <typename F> void f_In(K F &&_f) {  } };
struct T15 { CFn m_f; int m_i; T15(); T15(T15 const &); ~T15(); template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T16 { CFn m_f; int m_i; T16(); T16(T16 const &); ~T16(); template <typename F> void f_In(K F &&_f) {  } };
struct T17 { CFo m_f; T17(); T17(T17 const &); ~T17() { } template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T18 { CFo m_f; T18(); T18(T18 const &); ~T18() { } template <typename F> void f_In(K F &&_f) {  } };
struct T19 { CFn m_f; T19(); T19(T19 const &); ~T19() { } template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T20 { CFn m_f; T20(); T20(T20 const &); ~T20() { } template <typename F> void f_In(K F &&_f) {  } };
struct T21 { void *m_p; T21(); T21(T21 const &); ~T21() { } template <typename F> void f_In(K F &&_f) {  } };
struct T22 { void *m_p; T22(); T22(T22 const &); ~T22() { } template <typename F> void f_In(K F &&_f) {  } };
struct T23 { CFn m_f; int m_i; T23(); T23(T23 const &); ~T23() { } template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T24 { CFn m_f; int m_i; T24(); T24(T24 const &); ~T24() { } template <typename F> void f_In(K F &&_f) {  } };
struct T25 { CFo m_f; T25(); T25(T25 const &); ~T25() { fg_May(); } template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T26 { CFo m_f; T26(); T26(T26 const &); ~T26() { fg_May(); } template <typename F> void f_In(K F &&_f) {  } };
struct T27 { CFn m_f; T27(); T27(T27 const &); ~T27() { fg_May(); } template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T28 { CFn m_f; T28(); T28(T28 const &); ~T28() { fg_May(); } template <typename F> void f_In(K F &&_f) {  } };
struct T29 { void *m_p; T29(); T29(T29 const &); ~T29() { fg_May(); } template <typename F> void f_In(K F &&_f) {  } };
struct T30 { void *m_p; T30(); T30(T30 const &); ~T30() { fg_May(); } template <typename F> void f_In(K F &&_f) {  } };
struct T31 { CFn m_f; int m_i; T31(); T31(T31 const &); ~T31() { fg_May(); } template <typename F> void f_In(K F &&_f) { m_f = _f; } };
struct T32 { CFn m_f; int m_i; T32(); T32(T32 const &); ~T32() { fg_May(); } template <typename F> void f_In(K F &&_f) {  } };
struct T33 { CFn m_f; T33(); T33(T33 const &); ~T33() { g_f = m_f; } template <typename F> void f_In(K F &&_f) { m_f = _f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_f' can refer to what 'T33' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T34 { CFn m_f; T34(); T34(T34 const &); ~T34() { g_f = m_f; } template <typename F> void f_In(K F &&_f) {  } };
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_f' can refer to what 'T34' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T35 { CFn m_f; int m_i; T35(); T35(T35 const &); ~T35() { g_f = m_f; } template <typename F> void f_In(K F &&_f) { m_f = _f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_f' can refer to what 'T35' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T36 { CFn m_f; int m_i; T36(); T36(T36 const &); ~T36() { g_f = m_f; } template <typename F> void f_In(K F &&_f) {  } };
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_f' can refer to what 'T36' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T37 { CFo m_f; T37(); T37(T37 const &);  template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T38 { CFo m_f; T38(); T38(T38 const &);  template <typename F> void f_In(K F const &_f) {  } };
struct T39 { CFn m_f; T39(); T39(T39 const &);  template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T40 { CFn m_f; T40(); T40(T40 const &);  template <typename F> void f_In(K F const &_f) {  } };
struct T41 { void *m_p; T41(); T41(T41 const &);  template <typename F> void f_In(K F const &_f) {  } };
struct T42 { void *m_p; T42(); T42(T42 const &);  template <typename F> void f_In(K F const &_f) {  } };
struct T43 { CFn m_f; int m_i; T43(); T43(T43 const &);  template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T44 { CFn m_f; int m_i; T44(); T44(T44 const &);  template <typename F> void f_In(K F const &_f) {  } };
struct T45 { CFo m_f; T45(); T45(T45 const &); ~T45(); template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T46 { CFo m_f; T46(); T46(T46 const &); ~T46(); template <typename F> void f_In(K F const &_f) {  } };
struct T47 { CFn m_f; T47(); T47(T47 const &); ~T47(); template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T48 { CFn m_f; T48(); T48(T48 const &); ~T48(); template <typename F> void f_In(K F const &_f) {  } };
struct T49 { void *m_p; T49(); T49(T49 const &); ~T49(); template <typename F> void f_In(K F const &_f) {  } };
struct T50 { void *m_p; T50(); T50(T50 const &); ~T50(); template <typename F> void f_In(K F const &_f) {  } };
struct T51 { CFn m_f; int m_i; T51(); T51(T51 const &); ~T51(); template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T52 { CFn m_f; int m_i; T52(); T52(T52 const &); ~T52(); template <typename F> void f_In(K F const &_f) {  } };
struct T53 { CFo m_f; T53(); T53(T53 const &); ~T53() { } template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T54 { CFo m_f; T54(); T54(T54 const &); ~T54() { } template <typename F> void f_In(K F const &_f) {  } };
struct T55 { CFn m_f; T55(); T55(T55 const &); ~T55() { } template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T56 { CFn m_f; T56(); T56(T56 const &); ~T56() { } template <typename F> void f_In(K F const &_f) {  } };
struct T57 { void *m_p; T57(); T57(T57 const &); ~T57() { } template <typename F> void f_In(K F const &_f) {  } };
struct T58 { void *m_p; T58(); T58(T58 const &); ~T58() { } template <typename F> void f_In(K F const &_f) {  } };
struct T59 { CFn m_f; int m_i; T59(); T59(T59 const &); ~T59() { } template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T60 { CFn m_f; int m_i; T60(); T60(T60 const &); ~T60() { } template <typename F> void f_In(K F const &_f) {  } };
struct T61 { CFo m_f; T61(); T61(T61 const &); ~T61() { fg_May(); } template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T62 { CFo m_f; T62(); T62(T62 const &); ~T62() { fg_May(); } template <typename F> void f_In(K F const &_f) {  } };
struct T63 { CFn m_f; T63(); T63(T63 const &); ~T63() { fg_May(); } template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T64 { CFn m_f; T64(); T64(T64 const &); ~T64() { fg_May(); } template <typename F> void f_In(K F const &_f) {  } };
struct T65 { void *m_p; T65(); T65(T65 const &); ~T65() { fg_May(); } template <typename F> void f_In(K F const &_f) {  } };
struct T66 { void *m_p; T66(); T66(T66 const &); ~T66() { fg_May(); } template <typename F> void f_In(K F const &_f) {  } };
struct T67 { CFn m_f; int m_i; T67(); T67(T67 const &); ~T67() { fg_May(); } template <typename F> void f_In(K F const &_f) { m_f = _f; } };
struct T68 { CFn m_f; int m_i; T68(); T68(T68 const &); ~T68() { fg_May(); } template <typename F> void f_In(K F const &_f) {  } };
struct T69 { CFn m_f; T69(); T69(T69 const &); ~T69() { g_f = m_f; } template <typename F> void f_In(K F const &_f) { m_f = _f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_f' can refer to what 'T69' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T70 { CFn m_f; T70(); T70(T70 const &); ~T70() { g_f = m_f; } template <typename F> void f_In(K F const &_f) {  } };
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_f' can refer to what 'T70' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T71 { CFn m_f; int m_i; T71(); T71(T71 const &); ~T71() { g_f = m_f; } template <typename F> void f_In(K F const &_f) { m_f = _f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_f' can refer to what 'T71' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T72 { CFn m_f; int m_i; T72(); T72(T72 const &); ~T72() { g_f = m_f; } template <typename F> void f_In(K F const &_f) {  } };
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_f' can refer to what 'T72' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is st{{.*}}
struct T73 { CFo m_f; T73(); T73(T73 const &);  template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T74 { CFo m_f; T74(); T74(T74 const &);  template <typename F> void f_In(K F _f) {  } };
struct T75 { CFn m_f; T75(); T75(T75 const &);  template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T76 { CFn m_f; T76(); T76(T76 const &);  template <typename F> void f_In(K F _f) {  } };
struct T77 { void *m_p; T77(); T77(T77 const &);  template <typename F> void f_In(K F _f) {  } };
struct T78 { void *m_p; T78(); T78(T78 const &);  template <typename F> void f_In(K F _f) {  } };
struct T79 { CFn m_f; int m_i; T79(); T79(T79 const &);  template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T80 { CFn m_f; int m_i; T80(); T80(T80 const &);  template <typename F> void f_In(K F _f) {  } };
struct T81 { CFo m_f; T81(); T81(T81 const &); ~T81(); template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T82 { CFo m_f; T82(); T82(T82 const &); ~T82(); template <typename F> void f_In(K F _f) {  } };
struct T83 { CFn m_f; T83(); T83(T83 const &); ~T83(); template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T84 { CFn m_f; T84(); T84(T84 const &); ~T84(); template <typename F> void f_In(K F _f) {  } };
struct T85 { void *m_p; T85(); T85(T85 const &); ~T85(); template <typename F> void f_In(K F _f) {  } };
struct T86 { void *m_p; T86(); T86(T86 const &); ~T86(); template <typename F> void f_In(K F _f) {  } };
struct T87 { CFn m_f; int m_i; T87(); T87(T87 const &); ~T87(); template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T88 { CFn m_f; int m_i; T88(); T88(T88 const &); ~T88(); template <typename F> void f_In(K F _f) {  } };
struct T89 { CFo m_f; T89(); T89(T89 const &); ~T89() { } template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T90 { CFo m_f; T90(); T90(T90 const &); ~T90() { } template <typename F> void f_In(K F _f) {  } };
struct T91 { CFn m_f; T91(); T91(T91 const &); ~T91() { } template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T92 { CFn m_f; T92(); T92(T92 const &); ~T92() { } template <typename F> void f_In(K F _f) {  } };
struct T93 { void *m_p; T93(); T93(T93 const &); ~T93() { } template <typename F> void f_In(K F _f) {  } };
struct T94 { void *m_p; T94(); T94(T94 const &); ~T94() { } template <typename F> void f_In(K F _f) {  } };
struct T95 { CFn m_f; int m_i; T95(); T95(T95 const &); ~T95() { } template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T96 { CFn m_f; int m_i; T96(); T96(T96 const &); ~T96() { } template <typename F> void f_In(K F _f) {  } };
struct T97 { CFo m_f; T97(); T97(T97 const &); ~T97() { fg_May(); } template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T98 { CFo m_f; T98(); T98(T98 const &); ~T98() { fg_May(); } template <typename F> void f_In(K F _f) {  } };
struct T99 { CFn m_f; T99(); T99(T99 const &); ~T99() { fg_May(); } template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T100 { CFn m_f; T100(); T100(T100 const &); ~T100() { fg_May(); } template <typename F> void f_In(K F _f) {  } };
struct T101 { void *m_p; T101(); T101(T101 const &); ~T101() { fg_May(); } template <typename F> void f_In(K F _f) {  } };
struct T102 { void *m_p; T102(); T102(T102 const &); ~T102() { fg_May(); } template <typename F> void f_In(K F _f) {  } };
struct T103 { CFn m_f; int m_i; T103(); T103(T103 const &); ~T103() { fg_May(); } template <typename F> void f_In(K F _f) { m_f = _f; } };
struct T104 { CFn m_f; int m_i; T104(); T104(T104 const &); ~T104() { fg_May(); } template <typename F> void f_In(K F _f) {  } };
struct T105 { CFn m_f; T105(); T105(T105 const &); ~T105() { g_f = m_f; } template <typename F> void f_In(K F _f) { m_f = _f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_f' can refer to what 'T105' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T106 { CFn m_f; T106(); T106(T106 const &); ~T106() { g_f = m_f; } template <typename F> void f_In(K F _f) {  } };
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_f' can refer to what 'T106' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is s{{.*}}
struct T107 { CFn m_f; int m_i; T107(); T107(T107 const &); ~T107() { g_f = m_f; } template <typename F> void f_In(K F _f) { m_f = _f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_f' can refer to what 'T107' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T108 { CFn m_f; int m_i; T108(); T108(T108 const &); ~T108() { g_f = m_f; } template <typename F> void f_In(K F _f) {  } };
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_f' can refer to what 'T108' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is s{{.*}}
struct T109 { CFo m_f; T109(); T109(T109 const &);  void f_In(K CFo &&_f); };
struct T110 { CFn m_f; T110(); T110(T110 const &);  void f_In(K CFo &&_f); };
struct T111 { void *m_p; T111(); T111(T111 const &);  void f_In(K CFo &&_f); };
struct T112 { CFn m_f; int m_i; T112(); T112(T112 const &);  void f_In(K CFo &&_f); };
struct T113 { CFo m_f; T113(); T113(T113 const &); ~T113(); void f_In(K CFo &&_f); };
struct T114 { CFn m_f; T114(); T114(T114 const &); ~T114(); void f_In(K CFo &&_f); };
struct T115 { void *m_p; T115(); T115(T115 const &); ~T115(); void f_In(K CFo &&_f); };
struct T116 { CFn m_f; int m_i; T116(); T116(T116 const &); ~T116(); void f_In(K CFo &&_f); };
struct T117 { CFo m_f; T117(); T117(T117 const &); ~T117() { } void f_In(K CFo &&_f); };
struct T118 { CFn m_f; T118(); T118(T118 const &); ~T118() { } void f_In(K CFo &&_f); };
struct T119 { void *m_p; T119(); T119(T119 const &); ~T119() { } void f_In(K CFo &&_f); };
struct T120 { CFn m_f; int m_i; T120(); T120(T120 const &); ~T120() { } void f_In(K CFo &&_f); };
struct T121 { CFo m_f; T121(); T121(T121 const &); ~T121() { fg_May(); } void f_In(K CFo &&_f); };
struct T122 { CFn m_f; T122(); T122(T122 const &); ~T122() { fg_May(); } void f_In(K CFo &&_f); };
struct T123 { void *m_p; T123(); T123(T123 const &); ~T123() { fg_May(); } void f_In(K CFo &&_f); };
struct T124 { CFn m_f; int m_i; T124(); T124(T124 const &); ~T124() { fg_May(); } void f_In(K CFo &&_f); };
struct T125 { CFn m_f; T125(); T125(T125 const &); ~T125() { g_f = m_f; } void f_In(K CFo &&_f); };
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_f' can refer to what 'T125' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T126 { CFn m_f; int m_i; T126(); T126(T126 const &); ~T126() { g_f = m_f; } void f_In(K CFo &&_f); };
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_f' can refer to what 'T126' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T127 { CFo m_f; T127(); T127(T127 const &);  void f_In(K CFo const &_f); };
struct T128 { CFn m_f; T128(); T128(T128 const &);  void f_In(K CFo const &_f); };
struct T129 { void *m_p; T129(); T129(T129 const &);  void f_In(K CFo const &_f); };
struct T130 { CFn m_f; int m_i; T130(); T130(T130 const &);  void f_In(K CFo const &_f); };
struct T131 { CFo m_f; T131(); T131(T131 const &); ~T131(); void f_In(K CFo const &_f); };
struct T132 { CFn m_f; T132(); T132(T132 const &); ~T132(); void f_In(K CFo const &_f); };
struct T133 { void *m_p; T133(); T133(T133 const &); ~T133(); void f_In(K CFo const &_f); };
struct T134 { CFn m_f; int m_i; T134(); T134(T134 const &); ~T134(); void f_In(K CFo const &_f); };
struct T135 { CFo m_f; T135(); T135(T135 const &); ~T135() { } void f_In(K CFo const &_f); };
struct T136 { CFn m_f; T136(); T136(T136 const &); ~T136() { } void f_In(K CFo const &_f); };
struct T137 { void *m_p; T137(); T137(T137 const &); ~T137() { } void f_In(K CFo const &_f); };
struct T138 { CFn m_f; int m_i; T138(); T138(T138 const &); ~T138() { } void f_In(K CFo const &_f); };
struct T139 { CFo m_f; T139(); T139(T139 const &); ~T139() { fg_May(); } void f_In(K CFo const &_f); };
struct T140 { CFn m_f; T140(); T140(T140 const &); ~T140() { fg_May(); } void f_In(K CFo const &_f); };
struct T141 { void *m_p; T141(); T141(T141 const &); ~T141() { fg_May(); } void f_In(K CFo const &_f); };
struct T142 { CFn m_f; int m_i; T142(); T142(T142 const &); ~T142() { fg_May(); } void f_In(K CFo const &_f); };
struct T143 { CFn m_f; T143(); T143(T143 const &); ~T143() { g_f = m_f; } void f_In(K CFo const &_f); };
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_f' can refer to what 'T143' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T144 { CFn m_f; int m_i; T144(); T144(T144 const &); ~T144() { g_f = m_f; } void f_In(K CFo const &_f); };
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_f' can refer to what 'T144' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T145 { CFo m_f; T145(); T145(T145 const &);  void f_In(K CFo _f); };
struct T146 { CFn m_f; T146(); T146(T146 const &);  void f_In(K CFo _f); };
struct T147 { void *m_p; T147(); T147(T147 const &);  void f_In(K CFo _f); };
struct T148 { CFn m_f; int m_i; T148(); T148(T148 const &);  void f_In(K CFo _f); };
struct T149 { CFo m_f; T149(); T149(T149 const &); ~T149(); void f_In(K CFo _f); };
struct T150 { CFn m_f; T150(); T150(T150 const &); ~T150(); void f_In(K CFo _f); };
struct T151 { void *m_p; T151(); T151(T151 const &); ~T151(); void f_In(K CFo _f); };
struct T152 { CFn m_f; int m_i; T152(); T152(T152 const &); ~T152(); void f_In(K CFo _f); };
struct T153 { CFo m_f; T153(); T153(T153 const &); ~T153() { } void f_In(K CFo _f); };
struct T154 { CFn m_f; T154(); T154(T154 const &); ~T154() { } void f_In(K CFo _f); };
struct T155 { void *m_p; T155(); T155(T155 const &); ~T155() { } void f_In(K CFo _f); };
struct T156 { CFn m_f; int m_i; T156(); T156(T156 const &); ~T156() { } void f_In(K CFo _f); };
struct T157 { CFo m_f; T157(); T157(T157 const &); ~T157() { fg_May(); } void f_In(K CFo _f); };
struct T158 { CFn m_f; T158(); T158(T158 const &); ~T158() { fg_May(); } void f_In(K CFo _f); };
struct T159 { void *m_p; T159(); T159(T159 const &); ~T159() { fg_May(); } void f_In(K CFo _f); };
struct T160 { CFn m_f; int m_i; T160(); T160(T160 const &); ~T160() { fg_May(); } void f_In(K CFo _f); };
struct T161 { CFn m_f; T161(); T161(T161 const &); ~T161() { g_f = m_f; } void f_In(K CFo _f); };
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_f' can refer to what 'T161' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T162 { CFn m_f; int m_i; T162(); T162(T162 const &); ~T162() { g_f = m_f; } void f_In(K CFo _f); };
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_f' can refer to what 'T162' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T163 { CFo m_f; T163(); T163(T163 const &);  template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T164 { CFo m_f; T164(); T164(T164 const &);  template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T165 { CFn m_f; T165(); T165(T165 const &);  template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T166 { CFn m_f; T166(); T166(T166 const &);  template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T167 { void *m_p; T167(); T167(T167 const &);  template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T168 { void *m_p; T168(); T168(T168 const &);  template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T169 { CFn m_f; int m_i; T169(); T169(T169 const &);  template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T170 { CFn m_f; int m_i; T170(); T170(T170 const &);  template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T171 { CFo m_f; T171(); T171(T171 const &); ~T171(); template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T172 { CFo m_f; T172(); T172(T172 const &); ~T172(); template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T173 { CFn m_f; T173(); T173(T173 const &); ~T173(); template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T174 { CFn m_f; T174(); T174(T174 const &); ~T174(); template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T175 { void *m_p; T175(); T175(T175 const &); ~T175(); template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T176 { void *m_p; T176(); T176(T176 const &); ~T176(); template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T177 { CFn m_f; int m_i; T177(); T177(T177 const &); ~T177(); template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T178 { CFn m_f; int m_i; T178(); T178(T178 const &); ~T178(); template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T179 { CFo m_f; T179(); T179(T179 const &); ~T179() { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T180 { CFo m_f; T180(); T180(T180 const &); ~T180() { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T181 { CFn m_f; T181(); T181(T181 const &); ~T181() { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T182 { CFn m_f; T182(); T182(T182 const &); ~T182() { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T183 { void *m_p; T183(); T183(T183 const &); ~T183() { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T184 { void *m_p; T184(); T184(T184 const &); ~T184() { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T185 { CFn m_f; int m_i; T185(); T185(T185 const &); ~T185() { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T186 { CFn m_f; int m_i; T186(); T186(T186 const &); ~T186() { } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T187 { CFo m_f; T187(); T187(T187 const &); ~T187() { fg_May(); } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T188 { CFo m_f; T188(); T188(T188 const &); ~T188() { fg_May(); } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T189 { CFn m_f; T189(); T189(T189 const &); ~T189() { fg_May(); } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T190 { CFn m_f; T190(); T190(T190 const &); ~T190() { fg_May(); } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T191 { void *m_p; T191(); T191(T191 const &); ~T191() { fg_May(); } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T192 { void *m_p; T192(); T192(T192 const &); ~T192() { fg_May(); } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T193 { CFn m_f; int m_i; T193(); T193(T193 const &); ~T193() { fg_May(); } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
struct T194 { CFn m_f; int m_i; T194(); T194(T194 const &); ~T194() { fg_May(); } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
struct T195 { CFn m_f; T195(); T195(T195 const &); ~T195() { g_f = m_f; } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_f' can refer to what 'T195' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T196 { CFn m_f; T196(); T196(T196 const &); ~T196() { g_f = m_f; } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_f' can refer to what 'T196' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is s{{.*}}
struct T197 { CFn m_f; int m_i; T197(); T197(T197 const &); ~T197() { g_f = m_f; } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) { m_f = _f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_f' can refer to what 'T197' is given to keep only as long as the object lives (DMibKeepsArgument),{{.*}}
struct T198 { CFn m_f; int m_i; T198(); T198(T198 const &); ~T198() { g_f = m_f; } template <typename F> void f_In(DMibKeepsCopyOfArgument F const &_f) {  } };
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_f' can refer to what 'T198' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is s{{.*}}
void t1() { CLock L; T1 B; B.f_In(USE); } // ? tr none fo body
void t2() { CLock L; T2 B; B.f_In(USE); } // ? tr none fo nobody
void t3() { CLock L; T3 B; B.f_In(USE); } // ? tr none fn body
void t4() { CLock L; T4 B; B.f_In(USE); } // ? tr none fn nobody
void t5() { CLock L; T5 B; B.f_In(USE); } // ? tr none vp body
void t6() { CLock L; T6 B; B.f_In(USE); } // ? tr none vp nobody
void t7() { CLock L; T7 B; B.f_In(USE); } // ? tr none two body
void t8() { CLock L; T8 B; B.f_In(USE); } // ? tr none two nobody
void t9() { CLock L; T9 B; B.f_In(USE); } // ? tr decl fo body
void t10() { CLock L; T10 B; B.f_In(USE); } // ? tr decl fo nobody
void t11() { CLock L; T11 B; B.f_In(USE); } // ? tr decl fn body
void t12() { CLock L; T12 B; B.f_In(USE); } // ? tr decl fn nobody
void t13() { CLock L; T13 B; B.f_In(USE); } // ? tr decl vp body
void t14() { CLock L; T14 B; B.f_In(USE); } // ? tr decl vp nobody
void t15() { CLock L; T15 B; B.f_In(USE); } // ? tr decl two body
void t16() { CLock L; T16 B; B.f_In(USE); } // ? tr decl two nobody
void t17() { CLock L; T17 B; B.f_In(USE); } // ? tr empty fo body
void t18() { CLock L; T18 B; B.f_In(USE); } // ? tr empty fo nobody
void t19() { CLock L; T19 B; B.f_In(USE); } // ? tr empty fn body
void t20() { CLock L; T20 B; B.f_In(USE); } // ? tr empty fn nobody
void t21() { CLock L; T21 B; B.f_In(USE); } // ? tr empty vp body
void t22() { CLock L; T22 B; B.f_In(USE); } // ? tr empty vp nobody
void t23() { CLock L; T23 B; B.f_In(USE); } // ? tr empty two body
void t24() { CLock L; T24 B; B.f_In(USE); } // ? tr empty two nobody
void t25() { CLock L; T25 B; B.f_In(USE); } // ? tr seen fo body
void t26() { CLock L; T26 B; B.f_In(USE); } // ? tr seen fo nobody
void t27() { CLock L; T27 B; B.f_In(USE); } // ? tr seen fn body
void t28() { CLock L; T28 B; B.f_In(USE); } // ? tr seen fn nobody
void t29() { CLock L; T29 B; B.f_In(USE); } // ? tr seen vp body
void t30() { CLock L; T30 B; B.f_In(USE); } // ? tr seen vp nobody
void t31() { CLock L; T31 B; B.f_In(USE); } // ? tr seen two body
void t32() { CLock L; T32 B; B.f_In(USE); } // ? tr seen two nobody
void t33() { CLock L; T33 B; B.f_In(USE); } // ? tr gives fn body
void t34() { CLock L; T34 B; B.f_In(USE); } // ? tr gives fn nobody
void t35() { CLock L; T35 B; B.f_In(USE); } // ? tr gives two body
void t36() { CLock L; T36 B; B.f_In(USE); } // ? tr gives two nobody
void t37() { CLock L; T37 B; B.f_In(USE); } // ? tc none fo body
void t38() { CLock L; T38 B; B.f_In(USE); } // ? tc none fo nobody
void t39() { CLock L; T39 B; B.f_In(USE); } // ? tc none fn body
void t40() { CLock L; T40 B; B.f_In(USE); } // ? tc none fn nobody
void t41() { CLock L; T41 B; B.f_In(USE); } // ? tc none vp body
void t42() { CLock L; T42 B; B.f_In(USE); } // ? tc none vp nobody
void t43() { CLock L; T43 B; B.f_In(USE); } // ? tc none two body
void t44() { CLock L; T44 B; B.f_In(USE); } // ? tc none two nobody
void t45() { CLock L; T45 B; B.f_In(USE); } // ? tc decl fo body
void t46() { CLock L; T46 B; B.f_In(USE); } // ? tc decl fo nobody
void t47() { CLock L; T47 B; B.f_In(USE); } // ? tc decl fn body
void t48() { CLock L; T48 B; B.f_In(USE); } // ? tc decl fn nobody
void t49() { CLock L; T49 B; B.f_In(USE); } // ? tc decl vp body
void t50() { CLock L; T50 B; B.f_In(USE); } // ? tc decl vp nobody
void t51() { CLock L; T51 B; B.f_In(USE); } // ? tc decl two body
void t52() { CLock L; T52 B; B.f_In(USE); } // ? tc decl two nobody
void t53() { CLock L; T53 B; B.f_In(USE); } // ? tc empty fo body
void t54() { CLock L; T54 B; B.f_In(USE); } // ? tc empty fo nobody
void t55() { CLock L; T55 B; B.f_In(USE); } // ? tc empty fn body
void t56() { CLock L; T56 B; B.f_In(USE); } // ? tc empty fn nobody
void t57() { CLock L; T57 B; B.f_In(USE); } // ? tc empty vp body
void t58() { CLock L; T58 B; B.f_In(USE); } // ? tc empty vp nobody
void t59() { CLock L; T59 B; B.f_In(USE); } // ? tc empty two body
void t60() { CLock L; T60 B; B.f_In(USE); } // ? tc empty two nobody
void t61() { CLock L; T61 B; B.f_In(USE); } // ? tc seen fo body
void t62() { CLock L; T62 B; B.f_In(USE); } // ? tc seen fo nobody
void t63() { CLock L; T63 B; B.f_In(USE); } // ? tc seen fn body
void t64() { CLock L; T64 B; B.f_In(USE); } // ? tc seen fn nobody
void t65() { CLock L; T65 B; B.f_In(USE); } // ? tc seen vp body
void t66() { CLock L; T66 B; B.f_In(USE); } // ? tc seen vp nobody
void t67() { CLock L; T67 B; B.f_In(USE); } // ? tc seen two body
void t68() { CLock L; T68 B; B.f_In(USE); } // ? tc seen two nobody
void t69() { CLock L; T69 B; B.f_In(USE); } // ? tc gives fn body
void t70() { CLock L; T70 B; B.f_In(USE); } // ? tc gives fn nobody
void t71() { CLock L; T71 B; B.f_In(USE); } // ? tc gives two body
void t72() { CLock L; T72 B; B.f_In(USE); } // ? tc gives two nobody
void t73() { CLock L; T73 B; B.f_In(USE); } // ? tv none fo body
void t74() { CLock L; T74 B; B.f_In(USE); } // ? tv none fo nobody
void t75() { CLock L; T75 B; B.f_In(USE); } // ? tv none fn body
void t76() { CLock L; T76 B; B.f_In(USE); } // ? tv none fn nobody
void t77() { CLock L; T77 B; B.f_In(USE); } // ? tv none vp body
void t78() { CLock L; T78 B; B.f_In(USE); } // ? tv none vp nobody
void t79() { CLock L; T79 B; B.f_In(USE); } // ? tv none two body
void t80() { CLock L; T80 B; B.f_In(USE); } // ? tv none two nobody
void t81() { CLock L; T81 B; B.f_In(USE); } // ? tv decl fo body
void t82() { CLock L; T82 B; B.f_In(USE); } // ? tv decl fo nobody
void t83() { CLock L; T83 B; B.f_In(USE); } // ? tv decl fn body
void t84() { CLock L; T84 B; B.f_In(USE); } // ? tv decl fn nobody
void t85() { CLock L; T85 B; B.f_In(USE); } // ? tv decl vp body
void t86() { CLock L; T86 B; B.f_In(USE); } // ? tv decl vp nobody
void t87() { CLock L; T87 B; B.f_In(USE); } // ? tv decl two body
void t88() { CLock L; T88 B; B.f_In(USE); } // ? tv decl two nobody
void t89() { CLock L; T89 B; B.f_In(USE); } // ? tv empty fo body
void t90() { CLock L; T90 B; B.f_In(USE); } // ? tv empty fo nobody
void t91() { CLock L; T91 B; B.f_In(USE); } // ? tv empty fn body
void t92() { CLock L; T92 B; B.f_In(USE); } // ? tv empty fn nobody
void t93() { CLock L; T93 B; B.f_In(USE); } // ? tv empty vp body
void t94() { CLock L; T94 B; B.f_In(USE); } // ? tv empty vp nobody
void t95() { CLock L; T95 B; B.f_In(USE); } // ? tv empty two body
void t96() { CLock L; T96 B; B.f_In(USE); } // ? tv empty two nobody
void t97() { CLock L; T97 B; B.f_In(USE); } // ? tv seen fo body
void t98() { CLock L; T98 B; B.f_In(USE); } // ? tv seen fo nobody
void t99() { CLock L; T99 B; B.f_In(USE); } // ? tv seen fn body
void t100() { CLock L; T100 B; B.f_In(USE); } // ? tv seen fn nobody
void t101() { CLock L; T101 B; B.f_In(USE); } // ? tv seen vp body
void t102() { CLock L; T102 B; B.f_In(USE); } // ? tv seen vp nobody
void t103() { CLock L; T103 B; B.f_In(USE); } // ? tv seen two body
void t104() { CLock L; T104 B; B.f_In(USE); } // ? tv seen two nobody
void t105() { CLock L; T105 B; B.f_In(USE); } // ? tv gives fn body
void t106() { CLock L; T106 B; B.f_In(USE); } // ? tv gives fn nobody
void t107() { CLock L; T107 B; B.f_In(USE); } // ? tv gives two body
void t108() { CLock L; T108 B; B.f_In(USE); } // ? tv gives two nobody
void t109() { CLock L; T109 B; B.f_In(USE); } // ? fr none fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t110() { CLock L; T110 B; B.f_In(USE); } // ? fr none fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t111() { CLock L; T111 B; B.f_In(USE); } // W known false until 7.2.1g: fr none vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t112() { CLock L; T112 B; B.f_In(USE); } // ? fr none two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t113() { CLock L; T113 B; B.f_In(USE); } // ? fr decl fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t114() { CLock L; T114 B; B.f_In(USE); } // ? fr decl fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t115() { CLock L; T115 B; B.f_In(USE); } // ? fr decl vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t116() { CLock L; T116 B; B.f_In(USE); } // ? fr decl two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t117() { CLock L; T117 B; B.f_In(USE); } // ? fr empty fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t118() { CLock L; T118 B; B.f_In(USE); } // ? fr empty fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t119() { CLock L; T119 B; B.f_In(USE); } // ? fr empty vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t120() { CLock L; T120 B; B.f_In(USE); } // ? fr empty two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t121() { CLock L; T121 B; B.f_In(USE); } // ? fr seen fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t122() { CLock L; T122 B; B.f_In(USE); } // ? fr seen fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t123() { CLock L; T123 B; B.f_In(USE); } // ? fr seen vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t124() { CLock L; T124 B; B.f_In(USE); } // ? fr seen two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t125() { CLock L; T125 B; B.f_In(USE); } // ? fr gives fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t126() { CLock L; T126 B; B.f_In(USE); } // ? fr gives two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t127() { CLock L; T127 B; B.f_In(USE); } // ? fc none fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t128() { CLock L; T128 B; B.f_In(USE); } // ? fc none fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t129() { CLock L; T129 B; B.f_In(USE); } // W known false until 7.2.1g: fc none vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t130() { CLock L; T130 B; B.f_In(USE); } // ? fc none two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t131() { CLock L; T131 B; B.f_In(USE); } // ? fc decl fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t132() { CLock L; T132 B; B.f_In(USE); } // ? fc decl fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t133() { CLock L; T133 B; B.f_In(USE); } // ? fc decl vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t134() { CLock L; T134 B; B.f_In(USE); } // ? fc decl two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t135() { CLock L; T135 B; B.f_In(USE); } // ? fc empty fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t136() { CLock L; T136 B; B.f_In(USE); } // ? fc empty fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t137() { CLock L; T137 B; B.f_In(USE); } // ? fc empty vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t138() { CLock L; T138 B; B.f_In(USE); } // ? fc empty two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t139() { CLock L; T139 B; B.f_In(USE); } // ? fc seen fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t140() { CLock L; T140 B; B.f_In(USE); } // ? fc seen fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t141() { CLock L; T141 B; B.f_In(USE); } // ? fc seen vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t142() { CLock L; T142 B; B.f_In(USE); } // ? fc seen two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t143() { CLock L; T143 B; B.f_In(USE); } // ? fc gives fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t144() { CLock L; T144 B; B.f_In(USE); } // ? fc gives two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t145() { CLock L; T145 B; B.f_In(USE); } // ? fv none fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t146() { CLock L; T146 B; B.f_In(USE); } // ? fv none fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t147() { CLock L; T147 B; B.f_In(USE); } // W known false until 7.2.1g: fv none vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t148() { CLock L; T148 B; B.f_In(USE); } // ? fv none two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t149() { CLock L; T149 B; B.f_In(USE); } // ? fv decl fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t150() { CLock L; T150 B; B.f_In(USE); } // ? fv decl fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t151() { CLock L; T151 B; B.f_In(USE); } // ? fv decl vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t152() { CLock L; T152 B; B.f_In(USE); } // ? fv decl two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t153() { CLock L; T153 B; B.f_In(USE); } // ? fv empty fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t154() { CLock L; T154 B; B.f_In(USE); } // ? fv empty fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t155() { CLock L; T155 B; B.f_In(USE); } // ? fv empty vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t156() { CLock L; T156 B; B.f_In(USE); } // ? fv empty two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t157() { CLock L; T157 B; B.f_In(USE); } // ? fv seen fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t158() { CLock L; T158 B; B.f_In(USE); } // ? fv seen fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t159() { CLock L; T159 B; B.f_In(USE); } // ? fv seen vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t160() { CLock L; T160 B; B.f_In(USE); } // ? fv seen two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t161() { CLock L; T161 B; B.f_In(USE); } // ? fv gives fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t162() { CLock L; T162 B; B.f_In(USE); } // ? fv gives two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t163() { CLock L; T163 B; B.f_In(USE); } // ? oc none fo body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t164() { CLock L; T164 B; B.f_In(USE); } // ? oc none fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t165() { CLock L; T165 B; B.f_In(USE); } // ? oc none fn body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t166() { CLock L; T166 B; B.f_In(USE); } // ? oc none fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t167() { CLock L; T167 B; B.f_In(USE); } // W known false until 7.2.1g: oc none vp body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t168() { CLock L; T168 B; B.f_In(USE); } // W known false until 7.2.1g: oc none vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t169() { CLock L; T169 B; B.f_In(USE); } // ? oc none two body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t170() { CLock L; T170 B; B.f_In(USE); } // ? oc none two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t171() { CLock L; T171 B; B.f_In(USE); } // ? oc decl fo body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t172() { CLock L; T172 B; B.f_In(USE); } // ? oc decl fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t173() { CLock L; T173 B; B.f_In(USE); } // ? oc decl fn body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t174() { CLock L; T174 B; B.f_In(USE); } // ? oc decl fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t175() { CLock L; T175 B; B.f_In(USE); } // ? oc decl vp body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t176() { CLock L; T176 B; B.f_In(USE); } // ? oc decl vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t177() { CLock L; T177 B; B.f_In(USE); } // ? oc decl two body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t178() { CLock L; T178 B; B.f_In(USE); } // ? oc decl two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t179() { CLock L; T179 B; B.f_In(USE); } // ? oc empty fo body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t180() { CLock L; T180 B; B.f_In(USE); } // ? oc empty fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t181() { CLock L; T181 B; B.f_In(USE); } // ? oc empty fn body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t182() { CLock L; T182 B; B.f_In(USE); } // ? oc empty fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t183() { CLock L; T183 B; B.f_In(USE); } // ? oc empty vp body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t184() { CLock L; T184 B; B.f_In(USE); } // ? oc empty vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t185() { CLock L; T185 B; B.f_In(USE); } // ? oc empty two body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t186() { CLock L; T186 B; B.f_In(USE); } // ? oc empty two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t187() { CLock L; T187 B; B.f_In(USE); } // ? oc seen fo body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t188() { CLock L; T188 B; B.f_In(USE); } // ? oc seen fo nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t189() { CLock L; T189 B; B.f_In(USE); } // ? oc seen fn body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t190() { CLock L; T190 B; B.f_In(USE); } // ? oc seen fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t191() { CLock L; T191 B; B.f_In(USE); } // ? oc seen vp body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t192() { CLock L; T192 B; B.f_In(USE); } // ? oc seen vp nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t193() { CLock L; T193 B; B.f_In(USE); } // ? oc seen two body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t194() { CLock L; T194 B; B.f_In(USE); } // ? oc seen two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t195() { CLock L; T195 B; B.f_In(USE); } // ? oc gives fn body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t196() { CLock L; T196 B; B.f_In(USE); } // ? oc gives fn nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t197() { CLock L; T197 B; B.f_In(USE); } // ? oc gives two body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void t198() { CLock L; T198 B; B.f_In(USE); } // ? oc gives two nobody
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
