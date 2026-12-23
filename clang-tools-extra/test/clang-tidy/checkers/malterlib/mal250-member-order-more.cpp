// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// More of the order of a class's members (7.5.4, 7.5.4a): right programs, and holders that keep a copy by their declaration.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#define K DMibKeepsArgument
#define KC [[clang::annotate("malterlib-keeps-copy-of-argument")]]
struct CD { int m_V = 0; CD(); ~CD(); void f_Get() const; };
void fg_Use(CD const *_p); extern bool g_b;
struct CEnd { CD const *m_p = nullptr; ~CEnd() { fg_Use(m_p); } void f_Set(K CD const *_p); DMibReplacesHeldValue void f_Clear(); };
using FF = NMib::NFunction::TCFunction<void ()>;
using NMib::NContainer::TCVector; using NMib::NContainer::TCMap;
struct CLs { CLs(); ~CLs(); void f_Add(K CD *_p); DMibReplacesHeldValue void f_Clear(); void f_Remove(CD *_p); void *m_p; };
// right: the object's own destructor lets go first
struct A01 { CEnd m_E; CD m_D; void f() { m_E.m_p = &m_D; } ~A01() { m_E.m_p = nullptr; } }; // W known false: cleared in the destructor, which f doesn't read
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A02 { CEnd m_E; CD m_D; void f() { m_E.f_Set(&m_D); } ~A02() { m_E.f_Clear(); } }; // W known false: by a declared clear, which f doesn't read
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct A03 { FF m_f; CD m_D; void f() { m_f = [this] { m_D.f_Get(); }; } ~A03() { m_f.f_Clear(); } }; // C captures this
struct A04 { CLs m_L; CD m_D; A04() { m_L.f_Add(&m_D); } ~A04() { m_L.f_Clear(); } }; // W known false: cleared in the destructor
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_D' ends before 'm_L' when their object is destroyed, since it is made after it,{{.*}}
// right: the holder's end reads nothing
struct B01 { TCVector<CD *> m_V; CD m_D; void f() { m_V.f_Insert(&m_D); } }; // C a list of raw pointers
struct B02 { TCMap<int, CD *> m_M; CD m_D; void f() { m_M[1] = &m_D; } }; // C a map of them
struct B03 { CD *m_p; CD m_D; B03() : m_p(&m_D) {} }; // C a pointer
struct B04 { CD &m_r; CD m_D; B04() : m_r(m_D) {} }; // C a reference
struct B05 { FF m_f; CD m_D; void f() { m_f = [this] { m_D.f_Get(); }; } }; // C captures this, not the member
struct B06 { FF m_f; CD m_D; void f() { m_f = [p = &m_D] { p->f_Get(); }; } }; // ? this function object declares no keep (the framework's does)
struct B07 { CEnd m_E; CD m_D; void f(CD *_p) { m_E.m_p = _p; } }; // C something else
struct B08 { CEnd m_E; CD m_D; void f(B08 &_o) { m_E.m_p = &_o.m_D; } }; // C another object's
struct B09 { CEnd m_E; CD m_D; void f() { CEnd E; E.m_p = &m_D; } }; // C a local
struct B10 { CD m_D; CEnd m_E; void f() { m_E.m_p = &m_D; } }; // C the order
struct B11 { CEnd m_E; static CD ms_D; void f() { m_E.m_p = &ms_D; } }; // C static
struct B12 { CEnd m_E; CD *m_p; void f() { m_E.m_p = m_p; } }; // C what a pointer points to
struct B13 { CEnd m_E; CD m_D; int m_n; void f() { m_n = m_D.m_V; } }; // C a number
// wrong
struct W01 { CEnd m_E; CD m_D; void f() { m_E.f_Set(&m_D); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct W02 { CLs m_L; CD m_D; W02() { m_L.f_Add(&m_D); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_D' ends before 'm_L' when their object is destroyed, since it is made after it,{{.*}}
struct W03 { CEnd m_E; CD m_D; void f() { m_E.m_p = &m_D; } ~W03() { if (g_b) m_E.m_p = nullptr; } }; // W only sometimes
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct W04 { TCVector<CEnd> m_V; CD m_D; void f() { CEnd E; E.m_p = &m_D; m_V.f_Insert(E); } }; // ? this list declares no keep
struct W05 { CEnd m_E; CD m_D; void f() { [&] { m_E.m_p = &m_D; }(); } }; // W in a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
template <typename T> struct TLc { TLc(); ~TLc(); void f_Insert(KC T const &_v); void f_Move(KC T &&_v); DMibOwnedPart T *m_p; };
struct CFc { CFc(); template <typename F> CFc(KC F const &_f) : m_p(new F(_f)) {} CFc(K KC CFc const &); CFc &operator = (K KC CFc const &); ~CFc(); void operator () () const; void *m_p; };
struct W06 { TLc<CEnd> m_V; CD m_D; void f() { CEnd E; E.m_p = &m_D; m_V.f_Insert(E); } }; // ? known miss: what a local whose class writes a destructor holds isn't followed when it is copied
struct W07 { CFc m_f; CD m_D; void f() { m_f = CFc([p = &m_D] { p->f_Get(); }); } }; // ? known miss: what a constructor that declares only the copy word is given isn't followed
struct W08 { CFc m_f; CD m_D; W08() : m_f([p = &m_D] { p->f_Get(); }) {} }; // W in the constructor
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_D' ends before 'm_f' when their object is destroyed, since it is made after it,{{.*}}
struct B14 { TLc<CD> m_V; CD m_D; void f() { m_V.f_Insert(m_D); } }; // C the list copies it
struct B15 { TLc<CD *> m_V; CD m_D; void f() { m_V.f_Insert(&m_D); } }; // W a class that isn't declared a collection writes a destructor (7.5.4a)
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_D' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct B16 { TLc<CEnd> m_V; CD m_D; void f() { CEnd E; m_V.f_Insert(E); } }; // C views nothing
struct B17 { CFc m_f; CD m_D; void f() { m_f = CFc([d = m_D] { d.f_Get(); }); } }; // C a copy
struct B18 { TLc<CD> m_V; CD m_D; void f() { m_V.f_Move(static_cast<CD &&>(m_D)); } }; // C moved in
struct W09 { TLc<CEnd> m_V; CD m_D; void f() { CEnd E; E.f_Set(&m_D); m_V.f_Insert(E); } }; // W copied into a list of what reads
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'm_D' ends before 'm_V' when their object is destroyed, since it is made after it,{{.*}}
struct CPl { CD const *m_p = nullptr; }; struct CHp { CPl m_P; ~CHp(); };
struct W10 { CHp m_E; CD m_D; void f() { CPl E; E.m_p = &m_D; m_E.m_P = E; } }; // W a plain copy
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct W11 { CHp m_E; CD m_D; void f() { m_E.m_P = CPl{&m_D}; } }; // W a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct B19 { CPl m_E; CD m_D; void f() { m_E.m_p = &m_D; } }; // C its end reads nothing
