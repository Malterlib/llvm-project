// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// R248: keeping functions whose own body gives the closure out, by what they are given beside it or to a global.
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
using UPtr = unsigned long; void *operator new(UPtr _n, void *_p) noexcept;
struct TIn { UPtr m_h; }; enum class EH : UPtr { X }; struct TMix { CD const *m_p; alignas(8) char m_b[8]; }; struct TMix2 { int const *m_p; UPtr m_h; }; struct TNaA { alignas(8) int m_a[2]; }; struct TFp { void (*m_f)(CFo const &); }; struct TBit { UPtr m_h : 48; }; struct TBy { alignas(8) char m_b[8]; }; struct TNar { unsigned m_h; }; struct TSt { static CFo *ms_p; }; struct TFn { void operator () (CFo const &_f) const; };
template <typename T> struct TS { void *m_p;
 void f_In(KA T const &_r, KCopy CFo const &_v) { *reinterpret_cast<CFo *>(_r.m_h) = _v; } // in
 void f_En(KA EH _r, KCopy CFo const &_v) { *reinterpret_cast<CFo *>(_r) = _v; } // enum
 void f_Nu(KA UPtr _r, KCopy CFo const &_v) { *reinterpret_cast<CFo *>(_r) = _v; } // number
 void f_Mi(KA TMix const &_r, KCopy CFo const &_v) { **reinterpret_cast<CFo *const *>(_r.m_b) = _v; } // mix
 void f_Na(KA TNaA const &_r, KCopy CFo const &_v) { **reinterpret_cast<CFo *const *>(_r.m_a) = _v; } // narrow array
 void f_By(KA TBy const &_r, KCopy CFo const &_v) { **reinterpret_cast<CFo *const *>(_r.m_b) = _v; } // bytes
 void f_Fp(KA TFp const &_r, KCopy CFo const &_v) { _r.m_f(_v); } // function pointer
 void f_Fn(KA TFn const &_r, KCopy CFo const &_v) { _r(_v); } // functor
 void f_Gl(KCopy CFo const &_v) { g_f = _v; } // itself, a global
 void f_GlF(KA CFo const &_v) { g_f = _v; } // itself, a global, declared to keep
};
void a01(TIn const &_r) { CD L; TS<TIn> T; T.f_In(_r, USE); } // W handle in a class
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a02(EH _r) { CD L; TS<TIn> T; T.f_En(_r, USE); } // W enum
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a03(UPtr _r) { CD L; TS<TIn> T; T.f_Nu(_r, USE); } // W number
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a04(TMix const &_r) { CD L; TS<TIn> T; T.f_Mi(_r, USE); } // W bytes beside a pointer to const
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a05(TNaA const &_r) { CD L; TS<TIn> T; T.f_Na(_r, USE); } // W two ints
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a06(TBy const &_r) { CD L; TS<TIn> T; T.f_By(_r, USE); } // W bytes
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a07(TFp const &_r) { CD L; TS<TIn> T; T.f_Fp(_r, USE); } // W function pointer
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a08(TFn const &_r) { CD L; TS<TIn> T; T.f_Fn(_r, USE); } // W functor
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a09() { CD L; TS<TIn> T; T.f_Gl(USE); } // W its own body
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a10() { CD L; TS<TIn> T; T.f_GlF(USE); } // W its own body
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
