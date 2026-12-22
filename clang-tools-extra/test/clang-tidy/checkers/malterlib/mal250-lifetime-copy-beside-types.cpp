// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// R248: a closure given as a copy beside another argument of each kind of type.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
#define KCopy [[clang::annotate("malterlib-keeps-copy-of-argument")]]
#define KA DMibKeepsArgument
struct CFd { CFd(); template <typename F> CFd(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFd(KA KCopy CFd const &); CFd(KA KCopy CFd &&); CFd &operator = (KA KCopy CFd const &); CFd &operator = (KA KCopy CFd &&); ~CFd(); void operator () () const; void *m_p; };
struct CSt { CFo m_fAdd; CFd m_fDec; }; inline CSt g_St; inline CFo g_f;
#define NAMED auto fAdd = [&] { (void)L; }
template <typename T> struct TCG01 { T &m_r; T m_Old; template <typename U> TCG01(T &_r, KA U &&_v) : m_r(_r), m_Old(_r) { _r = _v; } ~TCG01() { m_r = m_Old; } };
template <typename T> struct TCG02 { T &m_r; T m_Old; template <typename U> TCG02(T &_r, KA U &&_v) : m_r(_r), m_Old(_r) { _r = _v; }  };
template <typename T> struct TCG03 { T &m_r; T m_Old; template <typename U> TCG03(T &_r, KA KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; } ~TCG03() { m_r = m_Old; } };
template <typename T> struct TCG04 { T &m_r; T m_Old; template <typename U> TCG04(T &_r, KA KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; }  };
template <typename T> struct TCG05 { T &m_r; T m_Old; template <typename U> TCG05(T &_r, KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; } ~TCG05() { m_r = m_Old; } };
template <typename T> struct TCG06 { T &m_r; T m_Old; template <typename U> TCG06(T &_r, KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; }  };
template <typename T> struct TCG07 { T &m_r; T m_Old; template <typename U> TCG07(KA T &_r, KA U &&_v) : m_r(_r), m_Old(_r) { _r = _v; } ~TCG07() { m_r = m_Old; } };
template <typename T> struct TCG08 { T &m_r; T m_Old; template <typename U> TCG08(KA T &_r, KA U &&_v) : m_r(_r), m_Old(_r) { _r = _v; }  };
template <typename T> struct TCG09 { T &m_r; T m_Old; template <typename U> TCG09(KA T &_r, KA KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; } ~TCG09() { m_r = m_Old; } };
template <typename T> struct TCG10 { T &m_r; T m_Old; template <typename U> TCG10(KA T &_r, KA KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; }  };
template <typename T> struct TCG11 { T &m_r; T m_Old; template <typename U> TCG11(KA T &_r, KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; } ~TCG11() { m_r = m_Old; } };
template <typename T> struct TCG12 { T &m_r; T m_Old; template <typename U> TCG12(KA T &_r, KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; }  };
template <typename T> struct TCG13 { T &m_r; T m_Old; template <typename U> TCG13(T &_r, KA U &&_v) { (void)sizeof(_v); } ~TCG13(); };
template <typename T> struct TCG14 { T &m_r; T m_Old; template <typename U> TCG14(T &_r, KA U &&_v) { (void)sizeof(_v); }  };
template <typename T> struct TCG15 { T &m_r; T m_Old; template <typename U> TCG15(T &_r, KA KCopy U &&_v) { (void)sizeof(_v); } ~TCG15(); };
template <typename T> struct TCG16 { T &m_r; T m_Old; template <typename U> TCG16(T &_r, KA KCopy U &&_v) { (void)sizeof(_v); }  };
template <typename T> struct TCG17 { T &m_r; T m_Old; template <typename U> TCG17(T &_r, KCopy U &&_v) { (void)sizeof(_v); } ~TCG17(); };
template <typename T> struct TCG18 { T &m_r; T m_Old; template <typename U> TCG18(T &_r, KCopy U &&_v) { (void)sizeof(_v); }  };
template <typename T> struct TCG19 { T &m_r; T m_Old; template <typename U> TCG19(KA T &_r, KA U &&_v) { (void)sizeof(_v); } ~TCG19(); };
template <typename T> struct TCG20 { T &m_r; T m_Old; template <typename U> TCG20(KA T &_r, KA U &&_v) { (void)sizeof(_v); }  };
template <typename T> struct TCG21 { T &m_r; T m_Old; template <typename U> TCG21(KA T &_r, KA KCopy U &&_v) { (void)sizeof(_v); } ~TCG21(); };
template <typename T> struct TCG22 { T &m_r; T m_Old; template <typename U> TCG22(KA T &_r, KA KCopy U &&_v) { (void)sizeof(_v); }  };
template <typename T> struct TCG23 { T &m_r; T m_Old; template <typename U> TCG23(KA T &_r, KCopy U &&_v) { (void)sizeof(_v); } ~TCG23(); };
template <typename T> struct TCG24 { T &m_r; T m_Old; template <typename U> TCG24(KA T &_r, KCopy U &&_v) { (void)sizeof(_v); }  };
extern bool g_b;
#define USE [&] { ++L.m_V; }
struct CTo { template <typename T, typename U> void f_Put(KA T &_r, KCopy U &&_v) const { (void)sizeof(_v); } template <typename T, typename U> void f_PutP(KA T *_p, KCopy U &&_v) { (void)sizeof(_v); } template <typename T, typename U> void f_PutK(KA T &_r, KA KCopy U &&_v) { (void)sizeof(_v); } template <typename U> void f_PutD(KCopy U &&_v, KA CFo &_r = g_St.m_fAdd) { } template <typename T, typename U> void f_PutC(KA T const &_r, KCopy U &&_v) { (void)sizeof(_v); } template <typename T, typename U> void f_PutU(T &_r, KCopy U &&_v) { (void)sizeof(_v); } void *m_p; };
struct CRefH { CFo &m_r; }; struct CToH { void *m_p; template <typename U> void f_Put(KA CRefH _r, KCopy U &&_v) { (void)sizeof(_v); } };
#include "malterlib-not-given-back.h"
using UPtr = unsigned long; void *operator new(UPtr _n, void *_p) noexcept;
struct TBy { alignas(8) char m_b[8]; }; struct TBu { alignas(8) unsigned char m_b[16]; }; struct TIn { UPtr m_h; }; struct TInA { UPtr m_a[2]; }; struct TNar { int m_h; }; struct TNaA { int m_a[2]; }; struct TCh4 { char m_b[4]; }; struct TEmp { }; enum class EH : UPtr { X }; struct TEn { EH m_e; };
struct TMix { CD const *m_p; alignas(8) char m_b[8]; }; struct TMix2 { int const *m_p; UPtr m_h; }; struct TMix3 { int const *m_p; TBy m_b; }; struct TBase : TBy { }; struct TMem { TBy m_b; }; union TUn { UPtr m_n; char m_b[8]; }; struct TBit { UPtr m_h : 48; };
struct TMut { mutable CFo m_f; }; struct TMutI { mutable int m_n; }; struct TPoly { virtual ~TPoly(); virtual void f_Take(CFo const &_f) const; }; struct TPolyN { virtual void f_Take(CFo const &_f) const; int m_n; }; struct TInc; struct TCp { CFo const *m_p; }; struct TCi { int const *m_p; }; struct TOnlyV { void *m_p; }; struct TCv { void const *m_p; };
struct TPm { CFo CSt::*m_p; }; struct TFp { void (*m_f)(CFo const &); }; struct TFr { void (&m_f)(CFo const &); }; struct TAt { _Atomic(CFo *) m_p; }; struct TPp { CFo *const *m_p; }; struct TRr { CFo &&m_r; }; struct TArr { CFo *m_a[2]; }; struct TNest { struct { struct { CFo *m_p; } m_i; } m_o; }; struct TVol { int volatile *m_p; };
struct TStat { static CFo *ms_p; int m_n; }; struct TFwd { TInc *m_p; }; struct TFwdC { TInc const *m_p; }; struct TRec { TRec const *m_p; CFo *m_q; }; struct TRecN { TRecN const *m_p; int m_q; };
struct CY { void *m_p; template <typename T, typename U> void f_V(KA T _r, KCopy U &&_v) { (void)sizeof(_v); } template <typename T, typename U> void f_C(KA T const &_r, KCopy U &&_v) { (void)sizeof(_v); } template <typename T, typename U> void f_P(KA T const *_p, KCopy U &&_v) { (void)sizeof(_v); } template <typename T, typename U> void f_RR(KA T &&_r, KCopy U &&_v) { (void)sizeof(_v); } };
#define V(n, T) void n##v(T _t) { CD L; CY Y; Y.f_V<T>(_t, USE); } 
#define C(n, T) void n##c(T const &_t) { CD L; CY Y; Y.f_C<T>(_t, USE); } 
#define P(n, T) void n##p(T const *_t) { CD L; CY Y; Y.f_P<T>(_t, USE); } 
V(z01, TBy) // ? value TBy
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z01, TBy) // ? const & TBy
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z01, TBy) // ? const * TBy
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z02, TBu) // ? value TBu
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z02, TBu) // ? const & TBu
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z02, TBu) // ? const * TBu
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z03, TIn) // ? value TIn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z03, TIn) // ? const & TIn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z03, TIn) // ? const * TIn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z04, TInA) // ? value TInA
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z04, TInA) // ? const & TInA
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z04, TInA) // ? const * TInA
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z05, UPtr) // ? value UPtr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z05, UPtr) // ? const & UPtr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z05, UPtr) // ? const * UPtr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z06, EH) // ? value EH
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z06, EH) // ? const & EH
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z06, EH) // ? const * EH
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z07, TEn) // ? value TEn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z07, TEn) // ? const & TEn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z07, TEn) // ? const * TEn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z08, TNar) // ? value TNar
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z08, TNar) // ? const & TNar
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z08, TNar) // ? const * TNar
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z09, TNaA) // ? value TNaA
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z09, TNaA) // ? const & TNaA
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z09, TNaA) // ? const * TNaA
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z10, TCh4) // ? value TCh4
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z10, TCh4) // ? const & TCh4
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z10, TCh4) // ? const * TCh4
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z11, TEmp) // ? value TEmp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z11, TEmp) // ? const & TEmp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z11, TEmp) // ? const * TEmp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z12, TMix) // ? value TMix
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z12, TMix) // ? const & TMix
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z12, TMix) // ? const * TMix
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z13, TMix2) // ? value TMix2
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z13, TMix2) // ? const & TMix2
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z13, TMix2) // ? const * TMix2
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z14, TMix3) // ? value TMix3
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z14, TMix3) // ? const & TMix3
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z14, TMix3) // ? const * TMix3
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z15, TBase) // ? value TBase
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z15, TBase) // ? const & TBase
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z15, TBase) // ? const * TBase
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z16, TMem) // ? value TMem
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z16, TMem) // ? const & TMem
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z16, TMem) // ? const * TMem
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z17, TUn) // ? value TUn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z17, TUn) // ? const & TUn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z17, TUn) // ? const * TUn
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z18, TBit) // ? value TBit
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z18, TBit) // ? const & TBit
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z18, TBit) // ? const * TBit
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z19, TMut) // ? value TMut
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z19, TMut) // ? const & TMut
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z19, TMut) // ? const * TMut
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z20, TMutI) // ? value TMutI
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z20, TMutI) // ? const & TMutI
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z20, TMutI) // ? const * TMutI
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z21, TPoly) // ? const & TPoly
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z21, TPoly) // ? const * TPoly
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z22, TPolyN) // ? value TPolyN
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z22, TPolyN) // ? const & TPolyN
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z22, TPolyN) // ? const * TPolyN
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z23, TInc) // ? const & TInc
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z23, TInc) // ? const * TInc
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z24, TCp) // ? value TCp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z24, TCp) // ? const & TCp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z24, TCp) // ? const * TCp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z25, TCi) // ? value TCi
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z25, TCi) // ? const & TCi
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z25, TCi) // ? const * TCi
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z26, TOnlyV) // ? value TOnlyV
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z26, TOnlyV) // ? const & TOnlyV
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z26, TOnlyV) // ? const * TOnlyV
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z27, TCv) // ? value TCv
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z27, TCv) // ? const & TCv
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z27, TCv) // ? const * TCv
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z28, TPm) // ? value TPm
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z28, TPm) // ? const & TPm
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z28, TPm) // ? const * TPm
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z29, TFp) // ? value TFp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z29, TFp) // ? const & TFp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z29, TFp) // ? const * TFp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z30, TFr) // ? value TFr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z30, TFr) // ? const & TFr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z30, TFr) // ? const * TFr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z31, TAt) // ? value TAt
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z31, TAt) // ? const & TAt
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z31, TAt) // ? const * TAt
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z32, TPp) // ? value TPp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z32, TPp) // ? const & TPp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z32, TPp) // ? const * TPp
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z33, TRr) // ? const & TRr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z33, TRr) // ? const * TRr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z34, TArr) // ? value TArr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z34, TArr) // ? const & TArr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z34, TArr) // ? const * TArr
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z35, TNest) // ? value TNest
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z35, TNest) // ? const & TNest
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z35, TNest) // ? const * TNest
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z36, TVol) // ? value TVol
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z36, TVol) // ? const & TVol
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z36, TVol) // ? const * TVol
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z37, TStat) // ? value TStat
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z37, TStat) // ? const & TStat
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z37, TStat) // ? const * TStat
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z38, TFwd) // ? value TFwd
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z38, TFwd) // ? const & TFwd
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z38, TFwd) // ? const * TFwd
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z39, TFwdC) // ? value TFwdC
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z39, TFwdC) // ? const & TFwdC
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z39, TFwdC) // ? const * TFwdC
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z40, TRec) // ? value TRec
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z40, TRec) // ? const & TRec
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z40, TRec) // ? const * TRec
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z41, TRecN) // ? value TRecN
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z41, TRecN) // ? const & TRecN
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z41, TRecN) // ? const * TRecN
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z42, CFo) // ? value CFo
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z42, CFo) // ? const & CFo
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z42, CFo) // ? const * CFo
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z43, int) // ? value int
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z43, int) // ? const & int
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z43, int) // ? const * int
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z44, bool) // ? value bool
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z44, bool) // ? const & bool
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z44, bool) // ? const * bool
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z45, double) // ? value double
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z45, double) // ? const & double
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z45, double) // ? const * double
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z46, void *) // ? value void*
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z46, void *) // ? const & void*
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z46, void *) // ? const * void*
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z47, CSt) // ? value CSt
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z47, CSt) // ? const & CSt
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z47, CSt) // ? const * CSt
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
V(z48, CD) // ? value CD
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
C(z48, CD) // ? const & CD
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
P(z48, CD) // ? const * CD
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m01(void (*_f)(CFo const &)) { CD L; CY Y; Y.f_V(_f, USE); } // ? a function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m02() { CD L; CY Y; Y.f_V([](CFo const &_f) { g_f = _f; }, USE); } // ? a closure that captures nothing
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m03() { CD L; CY Y; Y.f_V(0, USE); } // ? a number
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m04() { CD L; CY Y; Y.f_V("text", USE); } // ? text
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m05() { CD L; CY Y; Y.f_V(nullptr, USE); } // ? null
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m06(CFo CSt::*_p) { CD L; CY Y; Y.f_V(_p, USE); } // ? a member pointer
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m07() { CD L; CFo f; CY Y; Y.f_V(&f, USE); } // ? local by pointer
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m08() { CD L; CY Y; Y.f_V(&g_f, USE); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m09() { CD L; int n = 0; CY Y; Y.f_V([&](CFo const &_f) { g_f = _f; ++n; }, USE); } // ? a closure that captures
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'n' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m10() { CD L; CY Y; Y.f_RR(CFo(), USE); } // ? a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m11() { CD L; CY Y; Y.f_V(NMib::NContainer::TCVector<int>(), USE); } // ? an owner of numbers
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
