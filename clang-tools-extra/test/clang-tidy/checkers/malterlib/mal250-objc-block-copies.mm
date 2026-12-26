// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -fobjc-exceptions -I %S/Inputs
// RUN: clang-tidy %s -checks='-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -std=c++23 -x objective-c++ -fobjc-abi-version=2 -fobjc-arc -fblocks -fobjc-exceptions -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=OFF %s
// OFF-NOT: {{warning|error}}:

// A block has a copy of its own of a variable that isn't `__block`, as a closure that captures it by value: what the copy holds decides,
// not the variable, and what the variable owns the copy has its own share or copy of. A variable that is a reference is captured as one.
// One that can only be moved can't be captured but as `__block`, which moves with the block: what it owns goes with it, what else it
// holds leaves. In a body that runs in place a view that an object holds is one of those that the object was given.
// Each block beside the same closure. W: reported; C: clean.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
namespace NObjects {
#define KEEPS DMibKeepsArgument
#define PART DMibReturnsPart()
typedef void (^FB)(); FB g_f; int g_n; int const *g_p; void fg_Use(int const *_p); struct CL { void *m_p; template <typename F> CL(F const &_f) : m_p(new F(_f)) { } }; CL *g_l; void sys_async(FB _f);
struct CObj { int m_n; int const *m_p; CObj(); CObj(CObj const &); ~CObj(); void f_Run() const; int const *f_Get() const; };
struct CPlain { int m_n; }; struct CView { int const *m_p; }; struct CLook { CLook(KEEPS int const &_r); CLook(CLook const &) = default; int const *m_p; };
template <typename T> struct TCShared { TCShared(); explicit TCShared(T *_p); TCShared(TCShared const &); ~TCShared(); T *operator -> () const; T &operator * () const; T *m_p; }; // an owner by its counted copies
struct CHolder { void a(); void b(); void c(); void a_l(); int m_n; };
void CHolder::a() { TCShared<CHolder> pThis = TCShared<CHolder>(this); sys_async(^() { pThis->b(); }); } // C its own share
void CHolder::a_l() { TCShared<CHolder> pThis = TCShared<CHolder>(this); g_l = new CL([pThis] { pThis->b(); }); } // C
void s02() { CObj L; g_f = ^{ L.f_Run(); }; } // C a copy of an object
void t02() { CObj L; g_l = new CL([L] { L.f_Run(); }); } // C
void s03() { CPlain L{1}; g_f = ^{ fg_Use(&L.m_n); }; } // C a plain struct
void t03() { CPlain L{1}; g_l = new CL([L] { fg_Use(&L.m_n); }); } // C
void s04() { int L = 1; CView v{&L}; g_f = ^{ fg_Use(v.m_p); }; } // W what the copy holds
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void t04() { int L = 1; CView v{&L}; g_l = new CL([v] { fg_Use(v.m_p); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s05() { int L = 1; CLook v(L); g_f = ^{ fg_Use(v.m_p); }; } // W what it was given to keep
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void t05() { int L = 1; CLook v(L); g_l = new CL([v] { fg_Use(v.m_p); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s06() { CObj L; CObj &r = L; g_f = ^{ r.f_Run(); }; } // W a reference is copied as one
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void t06() { CObj L; CObj &r = L; g_l = new CL([&r] { r.f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s07() { __block CObj L; g_f = ^{ L.f_Run(); }; } // C moves with the block
void s08() { CObj L; CObj const *p = &L; g_f = ^{ p->f_Run(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void t08() { CObj L; CObj const *p = &L; g_l = new CL([p] { p->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s09() { int L = 1; __block CView v{&L}; g_f = ^{ fg_Use(v.m_p); }; } // W what it holds
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s10(CObj const &_r) { g_f = ^{ _r.f_Run(); }; } // W a parameter by reference
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void t10(CObj const &_r) { g_l = new CL([&_r] { _r.f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void s11(CObj _v) { g_f = ^{ _v.f_Run(); }; } // C a parameter by value
void t11(CObj _v) { g_l = new CL([_v] { _v.f_Run(); }); } // C
void s12() { int L = 1; CView v{&L}; v.m_p = &g_n; g_f = ^{ fg_Use(v.m_p); }; } // C set again before
void t12() { int L = 1; CView v{&L}; v.m_p = &g_n; g_l = new CL([v] { fg_Use(v.m_p); }); } // C
void s13() { CObj L; ^{ g_p = &L.m_n; }(); } // W a part of the block's copy, kept
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void t13() { CObj L; [L] { g_p = &L.m_n; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: the closure's own copy of 'L' ends with the closure, but what refers to it is kept here (stored where it can be read after that, or captured by a clos{{.*}}
void s14() { int L = 1; CView v{&L}; ^{ g_p = v.m_p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void t14() { int L = 1; CView v{&L}; [v] { g_p = v.m_p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s15() { int L = 1; CView v{&L}; ^{ fg_Use(v.m_p); }(); } // C
void s16() { FB f; { int L = 1; CView v{&L}; f = ^{ fg_Use(v.m_p); }; } f(); } // W held by what outlives it
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but what refers to it is kept here in 'f', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void s17() { FB f; { CObj L; f = ^{ L.f_Run(); }; } f(); } // C the copy lives in the block
void s18() { TCShared<CObj> pL; { FB f = ^{ pL->f_Run(); }; g_f = f; } } // C
void s19() { CObj L; int const *q = &L.m_n; g_f = ^{ fg_Use(q); L.f_Run(); }; } // W the view beside the copy
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void t19() { CObj L; int const *q = &L.m_n; g_l = new CL([q, L] { fg_Use(q); L.f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void CHolder::b() { g_f = ^{ c(); }; } // C `this`, a copy of the pointer
void CHolder::c() { g_l = new CL([this] { b(); }); } // C
} // namespace NObjects
namespace NOwners {
#ifndef OWNED
#define OWNED [[clang::annotate("malterlib-owned-part")]]
#endif
#define KEEPS DMibKeepsArgument
#define PART DMibReturnsPart()
typedef void (^FB)(); FB g_f; int const *g_p; struct CL { void *m_p; template <typename F> CL(F const &_f) : m_p(new F(_f)) { } }; CL *g_l; void sys_async(FB _f); void fg_Use(int const *_p);
struct CObj { int m_n; CObj(); CObj(CObj const &); ~CObj(); void f_Run() const; };
template <typename T> struct TCData { TCData(); T *m_pNot; OWNED T *m_pPointTo; };
template <typename T> struct TCSharedPointer { TCSharedPointer(); explicit TCSharedPointer(T *_p); TCSharedPointer(TCSharedPointer const &); TCSharedPointer(TCSharedPointer &&); ~TCSharedPointer(); PART T *operator -> () const; PART T &operator * () const; PART T *f_Get() const; private: OWNED T *mp_p; };
template <typename T> struct TCSharedData { TCSharedData(); explicit TCSharedData(T *_p); TCSharedData(TCSharedData const &); ~TCSharedData(); PART T *operator -> () const; private: TCData<T> mp_Data; };
template <typename T> struct TCUniquePointer { TCUniquePointer(); explicit TCUniquePointer(T *_p); TCUniquePointer(TCUniquePointer const &) = delete; TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); PART T *operator -> () const; private: OWNED T *mp_p; };
struct CDeep { int m_n; CDeep(); CDeep(CDeep const &); ~CDeep(); OWNED int *m_pOwn; }; // public
struct CHolder { void a(); void a_l(); void b(); void b_l(); };
void CHolder::a() { TCSharedPointer<CObj> pThis(new CObj); sys_async(^() { pThis->f_Run(); }); } // C its own share
void CHolder::a_l() { TCSharedPointer<CObj> pThis(new CObj); g_l = new CL([pThis] { pThis->f_Run(); }); } // C
void CHolder::b() { TCSharedData<CObj> pThis(new CObj); sys_async(^() { pThis->f_Run(); }); } // C the pointer in its data
void CHolder::b_l() { TCSharedData<CObj> pThis(new CObj); g_l = new CL([pThis] { pThis->f_Run(); }); } // C
void o03() { TCSharedPointer<CObj> p; g_f = ^{ p->f_Run(); }; } // C
void q03() { TCSharedPointer<CObj> p; g_l = new CL([p] { p->f_Run(); }); } // C
void o04() { TCSharedPointer<CObj> p; CObj *q = p.f_Get(); g_f = ^{ q->f_Run(); }; } // W a pointer to what it owns
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void q04() { TCSharedPointer<CObj> p; CObj *q = p.f_Get(); g_l = new CL([q] { q->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void o05() { TCSharedPointer<CObj> p; TCSharedPointer<CObj> &r = p; g_f = ^{ r->f_Run(); }; } // W the reference
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void q05() { TCSharedPointer<CObj> p; TCSharedPointer<CObj> &r = p; g_l = new CL([&r] { r->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void o06() { __block TCSharedPointer<CObj> p; g_f = ^{ p->f_Run(); }; } // C moves with the block
void o07() { __block TCUniquePointer<CObj> p; g_f = ^{ p->f_Run(); }; } // C a move-only owner can only be __block
void q07() { TCUniquePointer<CObj> p; g_l = new CL([&p] { p->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void o08() { TCUniquePointer<CObj> p; TCUniquePointer<CObj> &r = p; g_f = ^{ r->f_Run(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void q08() { TCUniquePointer<CObj> p; TCUniquePointer<CObj> &r = p; g_l = new CL([&r] { r->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void o09() { CDeep d; g_f = ^{ fg_Use(d.m_pOwn); }; } // C a deep copy
void q09() { CDeep d; g_l = new CL([d] { fg_Use(d.m_pOwn); }); } // C
void o10() { CDeep d; int const *q = d.m_pOwn; g_f = ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'd' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void q10() { CDeep d; int const *q = d.m_pOwn; g_l = new CL([q] { fg_Use(q); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'd' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void o11() { FB f; { TCSharedPointer<CObj> p; f = ^{ p->f_Run(); }; } f(); } // C
void o12() { TCSharedPointer<CObj> p; ^{ p->f_Run(); }(); } // C
void o13(TCSharedPointer<CObj> _p) { g_f = ^{ _p->f_Run(); }; } // C
void q13(TCSharedPointer<CObj> _p) { g_l = new CL([_p] { _p->f_Run(); }); } // C
void o14(TCSharedPointer<CObj> const &_p) { g_f = ^{ _p->f_Run(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void q14(TCSharedPointer<CObj> const &_p) { g_l = new CL([&_p] { _p->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: '_p' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
void o15() { TCSharedPointer<CObj> p; TCSharedPointer<CObj> const *q = &p; g_f = ^{ (*q)->f_Run(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void q15() { TCSharedPointer<CObj> p; TCSharedPointer<CObj> const *q = &p; g_l = new CL([q] { (*q)->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
template <typename T> struct TCWeakPointer { TCWeakPointer(); TCWeakPointer(TCSharedPointer<T> const &); TCWeakPointer(TCWeakPointer const &); ~TCWeakPointer(); private: T *mp_p; };
template <typename T> struct TCVector { TCVector(); TCVector(TCVector const &); TCVector(TCVector &&); ~TCVector(); PART T &operator [] (int) const; int f_Len() const; void f_Insert(KEEPS T _v); private: OWNED T *mp_p; };
void o16() { TCSharedPointer<CObj> p; TCWeakPointer<CObj> w(p); g_f = ^{ (void)&w; }; } // C a weak one
void q16() { TCSharedPointer<CObj> p; TCWeakPointer<CObj> w(p); g_l = new CL([w] { (void)&w; }); } // C
void o17() { TCVector<int> v; g_f = ^{ fg_Use(&v[0]); }; } // C a buffer is copied
void q17() { TCVector<int> v; g_l = new CL([v] { fg_Use(&v[0]); }); } // C
void o18() { TCVector<int> v; int const *q = &v[0]; g_f = ^{ fg_Use(q); }; } // W a pointer to an element
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'v' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void q18() { TCVector<int> v; int const *q = &v[0]; g_l = new CL([q] { fg_Use(q); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'v' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void o19() { int L = 1; TCVector<int *> v; v.f_Insert(&L); g_f = ^{ (void)v.f_Len(); }; } // W the elements point to a local
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void q19() { int L = 1; TCVector<int *> v; v.f_Insert(&L); g_l = new CL([v] { (void)v.f_Len(); }); } // C, but it has one: a copy constructor that declares nothing
struct CMember { TCSharedPointer<CObj> m_p; TCVector<int> m_v; int m_n; }; struct CBoth { TCSharedPointer<CObj> m_p; int const *m_q; };
void o20() { CMember m; g_f = ^{ m.m_p->f_Run(); }; } // C owners in a struct
void q20() { CMember m; g_l = new CL([m] { m.m_p->f_Run(); }); } // C
void o21() { int L = 1; CBoth m{TCSharedPointer<CObj>(), &L}; g_f = ^{ m.m_p->f_Run(); }; } // C, but it has one: the view beside an owner in a class that is copied by its members
void q21() { int L = 1; CBoth m{TCSharedPointer<CObj>(), &L}; g_l = new CL([m] { m.m_p->f_Run(); }); } // C, but it has one: the view beside an owner in a class that is copied by its members
void o22() { TCSharedPointer<CObj> p; CBoth m{p, &p->m_n}; g_f = ^{ fg_Use(m.m_q); }; } // both share
void q22() { TCSharedPointer<CObj> p; CBoth m{p, &p->m_n}; g_l = new CL([m] { fg_Use(m.m_q); }); } //
void o23() { TCUniquePointer<CObj> p; CObj *q = p.operator -> (); g_f = ^{ q->f_Run(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void q23() { TCUniquePointer<CObj> p; CObj *q = p.operator -> (); g_l = new CL([q] { q->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void o24() { TCSharedPointer<CObj> p; FB f = ^{ p->f_Run(); }; TCSharedPointer<CObj> r = p; g_f = f; } // C
struct CMeth { TCSharedPointer<CObj> m_p; void f() { g_f = ^{ m_p->f_Run(); }; } void g() { g_l = new CL([this] { m_p->f_Run(); }); } }; // C a member is reached through `this`
struct CKeep { int const *m_p; CKeep(); CKeep(CKeep const &); void f_Keep(KEEPS int const &_r); int const *f_At() const; };
void o26() { int L = 1; TCSharedPointer<CKeep> p; p->f_Keep(L); g_f = ^{ fg_Use(p->f_At()); }; } // W the shared object keeps a local
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void q26() { int L = 1; TCSharedPointer<CKeep> p; p->f_Keep(L); g_l = new CL([p] { fg_Use(p->f_At()); }); } // C, but it has one: a copy constructor that declares nothing
void o27() { TCSharedPointer<CObj> p; g_f = ^{ g_p = &p->m_n; }; } // C, but it is one: what a shared owner gives, others can keep
void q27() { TCSharedPointer<CObj> p; g_l = new CL([p] { g_p = &p->m_n; }); } // C, but it is one: what a shared owner gives, others can keep
void o28() { __block TCVector<int> v; g_f = ^{ fg_Use(&v[0]); }; } // C
void o29() { __block TCSharedPointer<CKeep> p; int L = 1; p->f_Keep(L); g_f = ^{ fg_Use(p->f_At()); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void o30() { TCSharedPointer<CObj> p; [&] { g_f = ^{ p->f_Run(); }; }(); } // W in a closure that has the owner by reference: the owner itself
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void q30() { TCSharedPointer<CObj> p; [&] { g_l = new CL([p] { p->f_Run(); }); }(); } // C
void o31() { TCSharedPointer<CObj> p; [p] { g_f = ^{ p->f_Run(); }; }(); } // C the closure's copy
void q31() { TCSharedPointer<CObj> p; [p] { g_l = new CL([p] { p->f_Run(); }); }(); } // C
void o32() { TCSharedPointer<CObj> p; g_f = ^{ g_f = ^{ p->f_Run(); }; }; } // C a block in a block
void q32() { TCSharedPointer<CObj> p; g_l = new CL([p] { g_l = new CL([p] { p->f_Run(); }); }); } // C
struct CSelf { int m_n; int *m_p; }; // a trivially copied one
void o33() { CSelf s; s.m_p = &s.m_n; g_f = ^{ fg_Use(s.m_p); }; } // W the copy points into the original
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void q33() { CSelf s; s.m_p = &s.m_n; g_l = new CL([s] { fg_Use(s.m_p); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void o34() { __block CSelf s; s.m_p = &s.m_n; g_f = ^{ fg_Use(s.m_p); }; } // W so does the moved one
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void o35() { TCSharedPointer<CObj> p; FB f = ^{ p->f_Run(); }; f(); } // C a block that stays
void o36() { TCSharedPointer<TCSharedPointer<CObj>> p; g_f = ^{ (*p)->f_Run(); }; } // C an owner of an owner
void q36() { TCSharedPointer<TCSharedPointer<CObj>> p; g_l = new CL([p] { (*p)->f_Run(); }); } // C
void o37() { TCSharedPointer<CObj> const p; g_f = ^{ p->f_Run(); }; } // C const
void o38() { static TCSharedPointer<CObj> p; g_f = ^{ p->f_Run(); }; } // C static: not captured
struct CActor { void f_Queue(); void f_Run(); };
void CActor::f_Queue() // the form of the framework's run loops
{
	TCSharedPointer<CActor> pThis(this);
	sys_async
		(
			^()
			{
				pThis->f_Run();
			}
		)
	; // C
}
} // namespace NOwners
namespace NHeld {
typedef void (^FB)(); FB g_f; int g_n; int const *g_p; struct CView { int const *m_p; }; void fg_Use2(int const *_p); struct CNode; struct CView2 { CNode *m_pN; }; struct CDeepView { CView m_v; };
void a1() { int L = 1; CView v{&L}; ^{ g_p = v.m_p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c1() { int L = 1; CView v{&L}; auto f = [v] { g_p = v.m_p; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a2() { int L = 1; int const *q = &L; ^{ g_p = q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c2() { int L = 1; int const *q = &L; auto f = [q] { g_p = q; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a3() { int L = 1; CView v{&L}; FB f = ^{ g_p = v.m_p; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c3() { int L = 1; CView v{&L}; auto f = [&] { g_p = v.m_p; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a4() { int L = 1; __block CView v{&L}; ^{ g_p = v.m_p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a5() { CView v{&g_n}; ^{ g_p = v.m_p; }(); } // C
void c5() { CView v{&g_n}; auto f = [v] { g_p = v.m_p; }; f(); } // C
void a6() { int L = 1; CView v{&L}; g_p = ^{ return v.m_p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c6() { int L = 1; CView v{&L}; auto f = [v] { return v.m_p; }; g_p = f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a7() { int L = 1; CView v{&L}; int const *q = v.m_p; ^{ g_p = q; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c7() { int L = 1; CView v{&L}; int const *q = v.m_p; auto f = [q] { g_p = q; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
#define RUNS DMibRunsGivenFunctionInPlace
template <typename F> void fg_RunL(RUNS F const &_f) { _f(); } void fg_RunB(RUNS void (^_f)());
void a8() { int L = 1; CView v{&L}; fg_RunB(^{ g_p = v.m_p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c8() { int L = 1; CView v{&L}; fg_RunL([v] { g_p = v.m_p; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a9() { int L = 1; CView v{&L}; fg_RunB(^{ int const *q = v.m_p; g_p = q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c9() { int L = 1; CView v{&L}; fg_RunL([&] { int const *q = v.m_p; g_p = q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a10() { int L = 1; CView v{&L}; int const *q = v.m_p; fg_RunB(^{ g_p = q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c10() { int L = 1; CView v{&L}; int const *q = v.m_p; fg_RunL([q] { g_p = q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a11() { int L = 1; int const *q = &L; fg_RunB(^{ g_p = q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c11() { int L = 1; int const *q = &L; fg_RunL([q] { g_p = q; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a12() { int L = 1; CView v; v.m_p = &L; ^{ g_p = v.m_p; }(); } // W assigned
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c12() { int L = 1; CView v; v.m_p = &L; auto f = [v] { g_p = v.m_p; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
struct CLook2 { CLook2(); CLook2(DMibKeepsArgument int const &_r); void f_Keep(DMibKeepsArgument int const &_r); int const *m_p; };
void a13() { int L = 1; CLook2 v(L); ^{ g_p = v.m_p; }(); } // W given to keep
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c13() { int L = 1; CLook2 v(L); auto f = [v] { g_p = v.m_p; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void a14() { int L = 1; CLook2 v; v.f_Keep(L); ^{ g_p = v.m_p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void c14() { int L = 1; CLook2 v; v.f_Keep(L); auto f = [v] { g_p = v.m_p; }; f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void a15() { int L = 1; CView v{&L}; CView w = v; ^{ g_p = w.m_p; }(); } // W a copy
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a16() { int L = 1; CDeepView v{{&L}}; ^{ g_p = v.m_v.m_p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a17() { int L = 1; CDeepView v{{&L}}; g_p = ^{ return v.m_v.m_p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void a18() { int L = 1; CView v{&L}; ^{ int const *q = v.m_p; (void)*q; }(); } // C stays
void a19() { int L = 1; CView v{&L}; int const *o = nullptr; ^{ (void)*v.m_p; }(); (void)o; (void)v; } // C
void a20() { int L = 1; CView v{&L}; int const *r = ^{ return v.m_p; }(); (void)*r; } // C the result stays
void a21() { CView v{&g_n}; g_p = ^{ return v.m_p; }(); } // C
void a22(CView _v) { ^{ g_p = _v.m_p; }(); } // C the caller's
void c22(CView _v) { auto f = [_v] { g_p = _v.m_p; }; f(); } // C
void a23() { int L = 1; CView v{&L}; g_n = ^{ return *v.m_p; }(); } // C a number
void a24() { int L = 1; CView v{&L}; __block CView w; ^{ w.m_p = v.m_p; }(); (void)w; } // C both stay
void a25() { __block CView w{}; { int L = 1; CView v{&L}; ^{ w.m_p = v.m_p; }(); } fg_Use2(w.m_p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'L' ends with its scope, but what refers to it is kept here in 'w', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
struct CNode { CNode *m_pNext; }; CNode *g_pNode;
void a26() { CNode L; CView2 v{&L}; ^{ g_pNode = v.m_pN->m_pNext; }(); } // C what that holds in turn
} // namespace NHeld
// A pointer into what a shared owner owns, beside a copy of the owner in the same block.
namespace NBeside {
#ifndef OWNED
#define OWNED [[clang::annotate("malterlib-owned-part")]]
#endif
#define KEEPS DMibKeepsArgument
#define PART DMibReturnsPart()
typedef void (^FB)(); FB g_f; int const *g_p; struct CL { void *m_p; template <typename F> CL(F const &_f) : m_p(new F(_f)) { } }; CL *g_l; void sys_async(FB _f); void fg_Use(int const *_p);
struct CObj { int m_n; CObj(); CObj(CObj const &); ~CObj(); void f_Run() const; };
template <typename T> struct TCData { TCData(); T *m_pNot; OWNED T *m_pPointTo; };
template <typename T> struct TCSharedPointer { TCSharedPointer(); explicit TCSharedPointer(T *_p); TCSharedPointer(TCSharedPointer const &); TCSharedPointer(TCSharedPointer &&); TCSharedPointer &operator = (TCSharedPointer const &); ~TCSharedPointer(); PART T *operator -> () const; PART T &operator * () const; PART T *f_Get() const; private: OWNED T *mp_p; };
template <typename T> struct TCSharedData { TCSharedData(); explicit TCSharedData(T *_p); TCSharedData(TCSharedData const &); ~TCSharedData(); PART T *operator -> () const; private: TCData<T> mp_Data; };
template <typename T> struct TCUniquePointer { TCUniquePointer(); explicit TCUniquePointer(T *_p); TCUniquePointer(TCUniquePointer const &) = delete; TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); PART T *operator -> () const; private: OWNED T *mp_p; };
struct CDeep { int m_n; CDeep(); CDeep(CDeep const &); ~CDeep(); OWNED int *m_pOwn; }; // public
void a1() { TCSharedPointer<CObj> p(new CObj); CObj *q = p.f_Get(); g_f = ^{ p->f_Run(); q->f_Run(); }; } // C the owner beside it
void a2() { TCSharedPointer<CObj> p(new CObj); CObj *q = p.f_Get(); g_f = ^{ q->f_Run(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void c2() { TCSharedPointer<CObj> p(new CObj); CObj *q = p.f_Get(); g_l = new CL([q] { q->f_Run(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a3() { TCSharedPointer<CObj> p(new CObj); int const *q = &p->m_n; g_f = ^{ p->f_Run(); fg_Use(q); }; } // C a member
void a4() { TCSharedPointer<CObj> p(new CObj); CObj &r = *p; g_f = ^{ p->f_Run(); r.f_Run(); }; } // C
void a5() { TCSharedPointer<CObj> p(new CObj); g_f = ^{ p->f_Run(); }; g_f = ^{ p->f_Run(); }; } // C two shares
void a6() { TCSharedPointer<CObj> p(new CObj); { CObj *q = p.f_Get(); FB s = ^{ q->f_Run(); }; s(); } } // C stays
void a7() { TCUniquePointer<CObj> p(new CObj); CObj *q = p.operator -> (); FB s = ^{ q->f_Run(); }; s(); } // C
void a8() { TCSharedPointer<CObj> p(new CObj); g_f = ^{ CObj *q = p.f_Get(); q->f_Run(); }; } // C read in the block
template <typename T> struct TCVector { TCVector(); TCVector(TCVector const &); TCVector(TCVector &&); ~TCVector(); PART T &operator [] (int) const; int f_Len() const; void f_Insert(KEEPS T _v); private: OWNED T *mp_p; };
struct CKeep { int const *f_At() const; }; struct CVec { TCVector<int> m_v; };
struct CAnyF { void *m_p; CAnyF(); template <typename F> CAnyF(F _f) : m_p(new F(_f)) { } void operator () () const; }; extern CAnyF g_x; void fg_Any(CAnyF _f);
void a10() { TCSharedPointer<CObj> p(new CObj); int *q = &p->m_n; g_f = ^{ p->f_Run(); fg_Use(q); }; } // C
void c10() { TCSharedPointer<CObj> p(new CObj); int *q = &p->m_n; g_x = [p, q] { fg_Use(q); }; } // C
void a11() { TCSharedPointer<CObj> p(new CObj); CObj *q = p.f_Get(); g_f = ^{ p->f_Run(); q->f_Run(); }; } // C
void c11() { TCSharedPointer<CObj> p(new CObj); CObj *q = p.f_Get(); g_x = [p, q] { q->f_Run(); }; } // C
void a12() { TCSharedPointer<CObj> p(new CObj); CObj &r = *p; g_f = ^{ p->f_Run(); r.f_Run(); }; } // C
void c12() { TCSharedPointer<CObj> p(new CObj); CObj &r = *p; g_x = [p, &r] { r.f_Run(); }; } // C
void a15() { TCSharedPointer<CObj> p(new CObj); int *q = &p->m_n; g_f = ^{ p->f_Run(); fg_Use(q); }; g_f = ^{ fg_Use(q); }; } // W by one that hasn't the owner
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a16() { TCSharedPointer<CObj> p(new CObj); int *q = &p->m_n; p = TCSharedPointer<CObj>(new CObj); g_f = ^{ p->f_Run(); fg_Use(q); }; } // W it owns another now
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void c16() { TCSharedPointer<CObj> p(new CObj); int *q = &p->m_n; p = TCSharedPointer<CObj>(new CObj); g_x = [p, q] { fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a17() { TCUniquePointer<CObj> p(new CObj); __block int *q = &p->m_n; g_f = ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a18() { TCSharedPointer<CObj> p(new CObj); __block int *q = &p->m_n; g_f = ^{ p->f_Run(); fg_Use(q); }; } // W what is stored in it later isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a19() { __block TCSharedPointer<CObj> p(new CObj); int *q = &p->m_n; g_f = ^{ p->f_Run(); fg_Use(q); }; } // W the owner can be given another
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a20() { TCSharedPointer<CKeep> p(new CKeep); int const *q = p->f_At(); g_f = ^{ (void)*p; fg_Use(q); }; } // W an accessor gives it
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a21() { TCSharedPointer<CVec> p(new CVec); int const *q = &p->m_v[0]; g_f = ^{ (void)*p; fg_Use(q); }; } // W an element can end
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void c21() { TCSharedPointer<CVec> p(new CVec); int const *q = &p->m_v[0]; g_x = [p, q] { fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void a22() { FB h; { TCSharedPointer<CObj> p(new CObj); int *q = &p->m_n; h = ^{ p->f_Run(); fg_Use(q); }; } h(); } // C held by one that outlives both
void c15() { TCSharedPointer<CObj> p(new CObj); int *q = &p->m_n; g_x = [q, p] { fg_Use(q); }; g_x = [q] { fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
} // namespace NBeside
