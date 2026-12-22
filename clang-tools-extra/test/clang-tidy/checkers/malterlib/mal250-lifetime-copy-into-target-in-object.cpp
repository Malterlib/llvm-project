// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// R239, R248 (a): the target of a copy inside an object, an iterator, a view, an object with a reference: a closure given as a copy is reported whatever it
// is given beside.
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
struct CIt { CFo *m_p; CFo &operator * () const; }; struct CIt0 { void *m_p; CFo &operator * () const; }; struct CItV { CFo *m_p; CItV(KA CFo &_r); };
struct CN { void *m_p; template <typename U> void f_Ref(KA CRefH _r, KCopy U &&_v) { (void)sizeof(_v); } template <typename U> void f_RefC(KA CRefH const &_r, KCopy U &&_v) { (void)sizeof(_v); } template <typename U> void f_It(KA CIt _r, KCopy U &&_v) { (void)sizeof(_v); } template <typename U> void f_It0(KA CIt0 _r, KCopy U &&_v) { (void)sizeof(_v); } template <typename U> void f_V(KA CItV _r, KCopy U &&_v) { (void)sizeof(_v); } template <typename U> void f_CP(KA CIt const &_r, KCopy U &&_v) { *_r.m_p = _v; } };
template <typename T> struct TS { T &m_r; TS(KA CRefH _r, KCopy T const &_v); TS(KA CIt _r, KCopy T const &_v, int); };
void a01() { CD L; CN T; T.f_Ref(CRefH{g_St.m_fAdd}, USE); } // W an object with a reference
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a02() { CD L; CN T; T.f_RefC(CRefH{g_St.m_fAdd}, USE); } // W by a const reference to such (the temporary it is given is kept too, by the declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'T', which c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a03() { CD L; CN T; T.f_It(CIt{&g_St.m_fAdd}, USE); } // W an object with a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a04(CIt _i) { CD L; CN T; T.f_It(_i, USE); } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a05(CIt0 _i) { CD L; CN T; T.f_It0(_i, USE); } // W a parameter
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a06() { CD L; CN T; T.f_V(g_St.m_fAdd, USE); } // W converted to a view
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a07() { CD L; CN T; T.f_CP(CIt{&g_St.m_fAdd}, USE); } // W its body puts it there (the temporary it is given is kept too, by the declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'T', which c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:52: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a08() { CD L; NAMED; CN T; T.f_Ref(CRefH{g_St.m_fAdd}, fAdd); } // W named
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a09() { CD L; NAMED; CN T; T.f_CP(CIt{&g_St.m_fAdd}, fAdd); } // W named, its body (the temporary it is given is kept too, by the declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:40: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'T', which c{{.*}}
void a10() { CD L; NAMED; TS<CFo> S(CRefH{g_St.m_fAdd}, fAdd); } // W a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a11() { CD L; CFo f; CN T; T.f_CP(CIt{&f}, USE); } // W known false until 7.2.1g: a local target (the temporary it is given is kept too, by the declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'T', which c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a12() { CD L; NAMED; CFo f; CN T; T.f_CP(CIt{&f}, fAdd); } // W known false until 7.2.1g: a local target (the temporary it is given is kept too, by the declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'T', which c{{.*}}
void a13() { CD L; NAMED; CTo T; T.f_PutK(g_St.m_fAdd, fAdd); } // W known miss of every head: also declared to keep
template <typename T> struct TInl { alignas(T) unsigned char m_Data[sizeof(T)]; TInl(T const &_v); T &operator * (); };
struct CNumV { int const *m_p; int m_n; };
struct CNq { void *m_p; template <typename U> void f_Inl(KA TInl<CFo *> _r, KCopy U &&_v) { (void)sizeof(_v); } template <typename U> void f_Num(KA CNumV _r, KCopy U &&_v) { (void)sizeof(_v); } template <typename U> void f_N(KA int _r, KCopy U &&_v) { (void)sizeof(_v); } };
void d01() { CD L; CNq T; T.f_Inl(TInl<CFo *>(&g_St.m_fAdd), USE); } // W a pointer in inline storage
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d02(int const *_p) { CD L; CNq T; T.f_Num(CNumV{_p, 1}, USE); } // W known false until 7.2.1g: only a number that is const is reached
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void d03() { CD L; CNq T; T.f_N(1, USE); } // W known false until 7.2.1g: a number
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
