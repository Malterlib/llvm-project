// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// R239: a closure given to a parameter that is declared to keep only a copy, beside a target that the same call is declared to keep and can
// write, may be put into that target. Given as a copy it is reported whatever the target is (R248 (a)), until 7.2.1g.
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
template <typename T> struct TCG11 { T &m_r; T m_Old; template <typename U> TCG11(KA T &_r, KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; } ~TCG11() { m_r = m_Old; } };
template <typename T> struct TCG12 { T &m_r; T m_Old; template <typename U> TCG12(KA T &_r, KCopy U &&_v) : m_r(_r), m_Old(_r) { _r = _v; }  };
template <typename T> struct TCG14 { T &m_r; T m_Old; template <typename U> TCG14(T &_r, KA U &&_v);  };
template <typename T> struct TCG23 { T &m_r; T m_Old; template <typename U> TCG23(KA T &_r, KCopy U &&_v); ~TCG23(); };
template <typename T> struct TCG24 { T &m_r; T m_Old; template <typename U> TCG24(KA T &_r, KCopy U &&_v);  };
template <typename T> struct TGn { template <typename U> void f_Put(KA T &_r, KCopy U &&_v) { _r = _v; } template <typename U> void f_PutP(KA T *_p, KCopy U &&_v) { *_p = _v; } template <typename U> void f_PutC(KA T const &_r, KCopy U &&_v) { } template <typename U> void f_PutB(KA T &_r, KA KCopy U &&_v) { _r = _v; } }; struct CHs { CFo m_f; }; CFo &fg_Any(); struct CNx { void *m_p; CNx(); template <typename F> void f_Cp(KCopy F const &_f) { } void f_Set(KA CFo const &_f); void f_Give(); void f_GiveC() const; };
template <typename T> struct TRf { T &m_r; template <typename U> TRf(KA T &_r, KCopy U &&_v) : m_r(_r) { _r = _v; } }; template <typename T> struct TRn { T &m_r; template <typename U> TRn(KA T &_r, KCopy U &&_v); };
inline void k00() { CD L; TRf<CFo> Set(g_St.m_fAdd, [&] { (void)L; }); } // W known miss of every head, a closure without a name given to a constructor: a static target
inline void k01() { CD L; auto c = [&] { (void)L; }; TRf<CFo> Set(g_St.m_fAdd, c); } // W a static target
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k02() { CD L; TRn<CFo> Set(g_St.m_fAdd, [&] { (void)L; }); } // W known miss of every head, a closure without a name given to a constructor: no body
inline void k03() { CD L; auto c = [&] { (void)L; }; TRn<CFo> Set(g_St.m_fAdd, c); } // W no body
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k04() { CD L; TRf<CFo> Set(fg_Any(), [&] { (void)L; }); } // W known miss of every head, a closure without a name given to a constructor: a target that is not told
inline void k05() { CD L; auto c = [&] { (void)L; }; TRf<CFo> Set(fg_Any(), c); } // W a target that is not told
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k06() { CD L; CFo &r = g_St.m_fAdd; TRf<CFo> Set(r, [&] { (void)L; }); } // W known miss of every head, a closure without a name given to a constructor: by a name
inline void k07() { CD L; auto c = [&] { (void)L; }; CFo &r = g_St.m_fAdd; TRf<CFo> Set(r, c); } // W by a name
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k08() { CD L; static CFo s; TRf<CFo> Set(s, [&] { (void)L; }); } // W known miss of every head, a closure without a name given to a constructor: a static local
inline void k09() { CD L; auto c = [&] { (void)L; }; static CFo s; TRf<CFo> Set(s, c); } // W a static local
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k10() { CD L; CFo o; TRf<CFo> Set(o, [&] { (void)L; }); } // C a local that ends before what it captures
inline void k11() { CD L; auto c = [&] { (void)L; }; CFo o; TRf<CFo> Set(o, c); } // W known false until 7.2.1g: a local that ends before what it captures
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k12() { CD L; CHs o; TRf<CFo> Set(o.m_f, [&] { (void)L; }); } // C a member of one
inline void k13() { CD L; auto c = [&] { (void)L; }; CHs o; TRf<CFo> Set(o.m_f, c); } // W known false until 7.2.1g: a member of one
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k14() { CD L; CFo o; TRf<CFo> Set(o, [&] { (void)L; }); g_f = o; } // W known miss of every head, a closure without a name given to a constructor: a local that is given out
inline void k15() { CD L; auto c = [&] { (void)L; }; CFo o; TRf<CFo> Set(o, c); g_f = o; } // W a local that is given out
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k16() { CD L; TGn<CFo> B; B.f_Put(g_f, [&] { (void)L; }); } // W a member function
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k17() { CD L; auto c = [&] { (void)L; }; TGn<CFo> B; B.f_Put(g_f, c); } // W a member function
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k18() { CD L; TGn<CFo> B; B.f_PutP(&g_f, [&] { (void)L; }); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k19() { CD L; auto c = [&] { (void)L; }; TGn<CFo> B; B.f_PutP(&g_f, c); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k20() { CD L; CFo o; TGn<CFo> B; B.f_Put(o, [&] { (void)L; }); } // W known false until 7.2.1g: a member function, a local
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k21() { CD L; auto c = [&] { (void)L; }; CFo o; TGn<CFo> B; B.f_Put(o, c); } // W known false until 7.2.1g: a member function, a local
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k22() { CD L; TGn<CFo> B; B.f_PutC(g_f, [&] { (void)L; }); } // W known false until 7.2.1g: to const, but what it points to isn't
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k23() { CD L; auto c = [&] { (void)L; }; TGn<CFo> B; B.f_PutC(g_f, c); } // W known false until 7.2.1g: to const, but what it points to isn't
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k24() { CD L; TGn<CFo> B; B.f_PutB(g_f, [&] { (void)L; }); } // ? declared to keep it itself
inline void k25() { CD L; auto c = [&] { (void)L; }; TGn<CFo> B; B.f_PutB(g_f, c); } // ? declared to keep it itself
inline void k26() { CD L; CNx B; B.f_Cp([&] { (void)L; }); } // W known false until 7.2.1g: nothing after
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k27() { CD L; auto c = [&] { (void)L; }; CNx B; B.f_Cp(c); } // W known false until 7.2.1g: nothing after
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k28() { CD L; CNx B; B.f_Cp([&] { (void)L; }); B.f_Give(); } // W undeclared after
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k29() { CD L; auto c = [&] { (void)L; }; CNx B; B.f_Cp(c); B.f_Give(); } // W undeclared after
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k30() { CD L; CNx B; B.f_Give(); B.f_Cp([&] { (void)L; }); } // W known false until 7.2.1g: before
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k31() { CD L; auto c = [&] { (void)L; }; CNx B; B.f_Give(); B.f_Cp(c); } // W known false until 7.2.1g: before
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k32() { CD L; CNx B; B.f_Set([&] { (void)L; }); B.f_GiveC(); } // W converted, after
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k33() { CD L; auto c = [&] { (void)L; }; CNx B; B.f_Set(c); B.f_GiveC(); } // W converted, after
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k34() { TRf<CFo> Set(g_St.m_fAdd, [] { }); } // C it captures nothing
inline void k35() { auto c = [] { }; TRf<CFo> Set(g_St.m_fAdd, c); } // C it captures nothing
inline void k36() { CFo o; { CD L; TRf<CFo> Set(o, [&] { (void)L; }); } } // W known miss of every head, a closure without a name given to a constructor: a local that ends after
inline void k37() { CFo o; { CD L; auto c = [&] { (void)L; }; TRf<CFo> Set(o, c); } } // W a local that ends after
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void k38(CFo _o) { CD L; TRf<CFo> Set(_o, [&] { (void)L; }); } // W known miss of every head, a closure without a name given to a constructor: a parameter ends after

// The forms of a review: a guard that puts its value into its target, with a destructor that restores it (known false until 7.2.1g) and without.
inline void tcg11_cfo() { CD L; NAMED; TCG11<CFo> Set(g_St.m_fAdd, fAdd); } // W known false until 7.2.1g: body | KA T &_r | KCopy U &&_v | restores
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void tcg11_cfd() { CD L; NAMED; TCG11<CFd> Set(g_St.m_fDec, fAdd); } // W known false until 7.2.1g: body | KA T &_r | KCopy U &&_v | restores
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void tcg12_cfo() { CD L; NAMED; TCG12<CFo> Set(g_St.m_fAdd, fAdd); } // W body | KA T &_r | KCopy U &&_v | no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void tcg12_cfd() { CD L; NAMED; TCG12<CFd> Set(g_St.m_fDec, fAdd); } // W body | KA T &_r | KCopy U &&_v | no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void tcg23_cfo() { CD L; NAMED; TCG23<CFo> Set(g_St.m_fAdd, fAdd); } // W known false until 7.2.1g: no body | KA T &_r | KCopy U &&_v | restores
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void tcg23_cfd() { CD L; NAMED; TCG23<CFd> Set(g_St.m_fDec, fAdd); } // W known false until 7.2.1g: no body | KA T &_r | KCopy U &&_v | restores
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void tcg24_cfo() { CD L; NAMED; TCG24<CFo> Set(g_St.m_fAdd, fAdd); } // W no body | KA T &_r | KCopy U &&_v | no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
inline void tcg24_cfd() { CD L; NAMED; TCG24<CFd> Set(g_St.m_fDec, fAdd); } // W no body | KA T &_r | KCopy U &&_v | no destructor
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
