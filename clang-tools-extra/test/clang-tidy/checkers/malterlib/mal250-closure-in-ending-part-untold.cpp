// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure put into a part of a local whose class writes a destructor: it can give the closure out, whether or not it shows what it holds.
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
struct CHan { CHan(); CHan(CHan const &); ~CHan(); void f_Add(K CPar const &_p); void f_Fn(K CFn const &_f); void f_Ptr(K CLock const *_p); void f_Ref(K CLock const &_p); DMibReplacesHeldValue void f_Clear(); };
struct CRaw { CLock const *m_p = nullptr; void f_Set(K CLock const *_p) { m_p = _p; } }; struct CRawD : CRaw { ~CRawD(); }; struct CHasFn { int m_n; CPar m_P; }; struct CBaseH : CHan { };
template <typename T> struct TV { TV(); TV(TV const &); ~TV(); void f_Insert(K T const &_v); T &operator [] (int); }; using NMib::NContainer::TCVector; template <typename T> struct TUq { TUq(); TUq(T *_p); TUq(TUq &&); ~TUq(); T *operator -> () const; T &operator * () const; DMibOwnedPart T *m_p; };
CLock &fg_Und(CLock &_r); CLock const *fg_UndP(CLock const &_r); CLock &fg_Any(); CLock const *fg_Part(DMibReturnsPart() CLock const &_r); CPar fg_MakeP(DMibReturnsPart() CFn const &_f); CPar fg_MakeU(CFn const &_f);
#define USE [&] { L.f_Use(); }
using NMib::NStorage::TCSharedPointer; namespace NOw { template <typename T> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(T *_p); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); T *operator -> () const; T &operator * () const; }; }
struct CC { CFn m_f; CFn m_g; CC(); CC(K DMibKeepsCopyOfArgument CC const &) = default; CC &operator = (CC const &) = default; ~CC() = default; }; inline CC g_CC;
struct CRef { CLock const *m_p = nullptr; }; struct CRdR { CLock const *m_p = nullptr; ~CRdR(); }; struct CRdF { CLock const *m_p = nullptr; int m_n; ~CRdF(); };
struct SW { CC m_P; ~SW() { g_CC = m_P; } }; struct SU { CC m_P; ~SU(); }; struct SN { CC m_P; }; struct SDf { CC m_P; ~SDf() = default; };
struct CWd { CC m_i; ~CWd() { g_CC = m_i; } }; struct S1 { CWd m_w; }; struct S2 { S1 m_1; int m_n; }; struct S3 { S2 m_2; ~S3(); }; struct S4 { CC m_P; CLock m_L; }; struct S5 { CC m_P; SW m_o; };
struct SB { CC m_P; }; struct SBd : SB { ~SBd() { g_CC = m_P; } }; struct SV { CC m_P; virtual ~SV() = default; }; struct SVd : SV { ~SVd() { g_CC = m_P; } }; struct SA { CC m_a[2]; ~SA(); }; struct SO { CFn m_f; ~SO() { g_f = m_f; } }; struct SO2 { SO m_o; CC m_P; };
template <typename T> struct TS { T m_P; ~TS() { g_CC = m_P; } }; template <typename T> struct TN { T m_P; };
#define MK CLock L; CC A; A.m_f = CFn(USE);
struct CKR { CC const *m_p = nullptr; void f_Refer(K CC &_c); CC const &f_Get() const { return *m_p; } }; struct CKRC { CC m_c; void f_Keep(K DMibKeepsCopyOfArgument CC const &_c); };
struct SWr { CKR m_K; ~SWr() { g_CC = *m_K.m_p; } }; struct SNr { CKR m_K; }; struct SWc { CKRC m_K; ~SWc() { g_CC = m_K.m_c; } };
struct SUq { TUq<CC> m_u; ~SUq() { g_CC = *m_u; } }; struct SVe { TCVector<CC> m_v; ~SVe() { g_CC = m_v[0]; } }; struct STv { TV<CC> m_v; ~STv() { g_CC = m_v[0]; } }; struct SOp { DMibOwnedPart CC *m_p; ~SOp() { g_CC = *m_p; } }; struct SPt { CC *m_p; ~SPt() { g_CC = *m_p; } }; struct SRf { CC &m_r; ~SRf() { g_CC = m_r; } }; struct SAn { union { int m_i; }; struct { CC m_P; }; ~SAn() { g_CC = m_P; } }; struct SGt { CC m_P; ~SGt() { g_CC = m_P; } CC &f_G(); DMibReturnsPart() CC &f_GP(); CC &operator * (); }; struct SFn { CC m_P; void f_Done() { g_CC = m_P; } }; struct SSh { TCSharedPointer<CC> m_s; ~SSh() { g_CC = *m_s; } };
struct SKs { CC m_P; void f_Set(K CFn const &_f); ~SKs() { g_CC = m_P; } }; struct CKm { CFn m_f; void f_Set(K CFn const &_f); }; struct SKm { CKm m_k; ~SKm() { g_f = m_k.m_f; } }; struct SKn { CKm m_k; }; struct SK2 { SKm m_o; }; struct SKd { CKm m_k; }; struct SKdd : SKd { ~SKdd() { g_f = m_k.m_f; } }; struct SKu { TUq<CKm> m_u; ~SKu() { g_f = m_u->m_f; } }; struct SKp { CKm *m_p; ~SKp() { g_f = m_p->m_f; } };
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_P' can refer to what 'SKs' is given to keep only as long as the object lives (DMibKeepsArgument), but here {{.*}}
struct CRun { CKm *m_p; CRun(K CKm &_k); ~CRun() { m_p->m_f(); } }; struct CRunO { CKm *m_p; CRunO(K CKm &_k); void f_Go(); }; struct CRunC { CC const *m_p; CRunC(K CC const &_c); ~CRunC() { m_p->m_f(); } };
extern int g_i; struct SFc { CC m_P; void f_Done() const { g_CC = m_P; } void f_Into(CC &o_c) const { o_c = m_P; } CC f_Copy() const { return m_P; } void f_Uns(); void f_UnsC() const; int f_Num() const; void operator () () { g_CC = m_P; } }; struct SFd : SFc { };
struct SGr { CC m_P; DMibReturnsPart() CC &f_GP(); DMibReturnsPart() CC *f_GPp(); ~SGr() { g_CC = m_P; } }; struct SGn { CC m_P; DMibReturnsPart() CC &f_GP(); }; CC &fg_PartR(DMibReturnsPart() SGr &_b);
// a function of the local given the copy
struct Sz0 { void *m_p; ~Sz0(); void f_Set(K CFn const &_f); template <typename F> void f_It(K F &&_f) { m_p = new CFn(_f); } CFn &f_G(); DMibReturnsPart() CFn &f_GP(); }; struct Sz1 { Sz0 m_v; }; struct Sz2 { CFn *m_p; ~Sz2(); void f_Set(K CFn const &_f); }; struct Sz3 { alignas(8) char m_b[32]; ~Sz3(); void f_Set(K CFn const &_f); }; struct Sz5; struct Sz4 { Sz5 *m_p; ~Sz4(); void f_Set(K CFn const &_f); };
template <typename T> struct Tz3 { Tz3(); ~Tz3(); DMibReturnsPart() T &operator [] (int); void f_Insert(K T const &_v); T *m_p; }; using NMib::NContainer::TCVector;
struct Y1 { CFn *m_p; ~Y1(); DMibReturnsPart() CFn &f_GP(); }; struct Y2 { alignas(8) char m_b[32]; ~Y2(); DMibReturnsPart() CFn &f_GP(); }; struct Y3 { Sz5 *m_p; ~Y3(); DMibReturnsPart() CFn &f_GP(); }; struct Y4 { void *m_p; DMibReturnsPart() CFn &f_GP(); }; struct Y5 { unsigned long m_h; ~Y5(); DMibReturnsPart() CFn &f_GP(); }; struct Y6 : Sz0 { }; struct Y7 { void *m_p; ~Y7() { g_f = f_GP(); } DMibReturnsPart() CFn &f_GP(); DMibReturnsPart() CFn *f_GPp(); }; struct Y8 { ~Y8(); DMibReturnsPart() CFn &f_GP(); };
void a03() { CLock L; Sz0 B; B.f_GP() = CFn(USE); } // W void *
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a11() { CLock L; Y1 B; B.f_GP() = CFn(USE); } // W a pointer to a callable
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a12() { CLock L; Y2 B; B.f_GP() = CFn(USE); } // W bytes
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a13() { CLock L; Y3 B; B.f_GP() = CFn(USE); } // W a class only declared
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a14() { CLock L; Y4 B; B.f_GP() = CFn(USE); } // clean, no destructor written: known false (R265)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a15() { CLock L; Y5 B; B.f_GP() = CFn(USE); } // W a number as wide as an address
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a16() { CLock L; Y6 B; B.f_GP() = CFn(USE); } // W a base
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a17() { CLock L; Y7 B; B.f_GP() = CFn(USE); } // W its destructor, seen, gives it out
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a18() { CLock L; Y7 B; *B.f_GPp() = CFn(USE); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a19() { CLock L; Y7 B; B.f_GP() = USE; } // W converted
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a20() { CLock L; Y7 B; auto &r = B.f_GP(); r = CFn(USE); } // W named first
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a21() { CLock L; TCVector<Y7> B; B[0].f_GP() = CFn(USE); } // W an element of a listed container
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a22() { CLock L; Y8 B; B.f_GP() = CFn(USE); } // W an empty class, its storage elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a23() { CLock L; Y7 B; [&] { B.f_GP() = CFn(USE); }(); } // W on the spot
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
