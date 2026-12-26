// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// R248 (a): each giving of a closure to a local holder, converted or as a copy, by itself: the last one, the only one, one of two ways.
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
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_p' can refer to what 'C2' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part of it, or what it holds is sto{{.*}}
void a01() { CLock L; C1 B; B.f_InC(USE); } // ? one, a copy
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a02() { CLock L; C1 B; B.f_InF(USE); } // ? one, converted
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a03() { CLock L; C1 B; B.f_It(USE); } // ? one, itself
void a04() { CLock L; C2 B; B.f_InC(USE); } // W one, its own body gives it out
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a05() { CLock L; auto F = USE; C1 B; B.f_InC(F); } // ? one, named
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a06() { CLock L; D1 B; B.f_InC(USE); } // ? one, a destructor
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a07() { CLock L; C1 B; auto &r = B; r.f_InC(USE); } // ? one, a reference
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a08() { [&] { CLock L; C1 B; B.f_InC(USE); }(); } // C (R251 (b)) one, on the spot
void a09() { CLock L; auto f = [&] { C1 B; B.f_InC(USE); }; f(); } // C (R251 (b)) one, in a named closure
void a10() { CLock L; C1 B; [&] { B.f_InC(USE); }(); } // ? one, given in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a11() { CLock L; for (int i = 0; i < 2; ++i) { C1 B; B.f_InC(USE); } } // ? one, made anew in the loop
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a12() { CLock L; C1 B; for (int i = 0; i < 2; ++i) B.f_InC(USE); } // W? a loop
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a13() { CLock L; C1 B; if (g_b) B.f_InC(USE); else B.f_InC(USE); } // ? one of two ways
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:65: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a14() { CLock L; C1 B; B.f_InC(USE); C1 A; A.f_Give(); } // ? another
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a15() { CLock L; C1 B; B += USE; } // ? operator
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a16() { CLock L; C1 B; B.f_Ch(USE).f_Ch(USE); } // ? chain
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a17() { CLock L; C1 B; (void)B.f_InN(USE, B.f_Num(1)); } // ? asked in its own arguments (the temporary it is given is kept too, by the declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'B', which c{{.*}}
void a18() { CLock L; C1 B; (B.f_InC(USE), B.f_Num(1)); } // W comma (the temporary it is given is kept too, by the declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'B', which c{{.*}}
void a19() { CLock L; C1 B; again: B.f_InC(USE); if (g_b) goto again; } // W? goto
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a20() { CLock L; C1 B; do { B.f_InC(USE); } while (g_b); } // W? loop
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a21() { CLock L; C1 B; for (;;) { B.f_InC(USE); break; } } // ? never again
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b01() { 
	CLock L; C1 B; 
	B.f_InC(USE); // ? first of two
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_InC(USE); // ? second of two
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
}
void b02() { 
	CLock L; C1 B; 
	B.f_InF(USE); // ? first of three
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_InF(USE); // ? second
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_InF(USE); // ? third
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
}
void b03() { 
	CLock L; CLock N; C1 B; 
	B.f_InC([&] { L.f_Use(); }); // ? L first
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_InC([&] { N.f_Use(); }); // ? N last
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'N' ends with its scope, but a view of it (its address, a re{{.*}}
}
void b04() { 
	CLock L; CLock N; C1 B; auto F1 = [&] { L.f_Use(); };
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	auto F2 = [&] { N.f_Use(); }; // ? named, last
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'N' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_InC(F1); 
	B.f_InC(F2);
}
void b05() { 
	CLock L; C1 B; 
	B.f_It(USE); // ? itself
	B.f_InC(USE); // ? copy, last
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
}
void b06() { 
	CLock L; C1 B; 
	B.f_InC(USE); // ? copy first
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_It(USE); // ? itself last
}
void b07() { 
	CLock L; C1 B; 
	B.f_InC([] { }); // C captures nothing
	B.f_InC(USE); // ? the only one with a capture, last
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
}
void b08() { 
	CLock L; C1 B; B.f_Num(1); // (the temporary it is given is kept too, by the declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'B', which c{{.*}}
	B.f_InC(USE); // ? called before only
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
}
void b09() { 
	CLock L; CLock N; C1 B; 
	B.f_InF([&] { L.f_Use(); }); // ? L, first
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_InF([&] { N.f_Use(); }); // ? N, second
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'N' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_Give(); // ? then given out
}
void b10() { 
	CLock L; C1 A; C1 B; 
	A.f_InC(USE); // ? A, one
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_InC(USE); // ? B, one
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
}
void b11() { 
	CLock L; C1 B; 
	if (g_b) B.f_InC(USE); // ? on a way, first
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
	B.f_InC(USE); // ? last
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
}
