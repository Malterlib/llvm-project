// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 19 item 3 (CONTRACTS.md §2.5.0, after the sixth audit, F3): every closure made while an object it
// captures is under initialization, whose own root or the root of any closure made in it loads an annotated member that
// doesn't have its value yet, is reported where it is made, wherever it goes (given to a call, wrapped in braces, kept in
// a member). The sixth audit's mc.cpp and mc2.cpp.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
int fg_NeedI(DMibStaticStorage int const *_p);
template <typename F> int fg_Run(F &&_f) { _f(); return 0; }
int fg_RunF(TCFunction<void ()> _f);
template <typename F> struct TWrap { F m_f; };
template <typename F> int fg_RunW(TWrap<F> _w) { _w.m_f(); return 0; }
template <typename F> struct TWrapC { F m_f; TWrapC(F _f) : m_f(_f) {} };
template <typename F> int fg_RunWC(TWrapC<F> _w) { _w.m_f(); return 0; }
template <typename F> int fg_RunWR(TWrap<F> const &_w) { _w.m_f(); return 0; }
struct C1 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C1() : m_i(fg_Run([this] { fg_Need(m_p); })) {} }; // B control
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C2 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C2() : m_i(fg_RunW(TWrap{[this] { fg_Need(m_p); }})) {} }; // B through a wrapper temporary
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C3 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C3(bool _b) : m_i(fg_RunF(_b ? TCFunction<void ()>([this] { fg_Need(m_p); }) : TCFunction<void ()>())) {} }; // B through a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C4 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C4() : m_i(fg_Run([this] { [this] { fg_Need(m_p); }(); })) {} }; // B nested in-place lambda
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C5 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C5() : m_i(fg_Run([this] { auto g = [this] { fg_Need(m_p); }; g(); })) {} }; // B nested lambda (its own root)
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C6 { int m_i; DMibStaticStorage int const *m_p = &gc_X; void f_Read() { fg_Need(m_p); } C6() : m_i(fg_Run([this] { f_Read(); })) {} }; // B (Assignment 91 item 4: a closure that leaves, made while m_p has no value: reported whatever it reads)
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
struct C7 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C7() : m_i(fg_Run([this] { fg_Need((*this).m_p); })) {} }; // B (*this).m_p
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C8 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C8() : m_i(fg_Run([&self = *this] { fg_Need(self.m_p); })) {} }; // B reference alias
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C9 { TCFunction<void ()> m_f; int m_i; DMibStaticStorage int const *m_p = &gc_X; C9() : m_f([this] { fg_Need(m_p); }), m_i((m_f(), 0)) {} }; // B kept, then called before m_p
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C10 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C10() : m_i([this] { return fg_Run([this] { fg_Need(m_p); }); }()) {} }; // B given from an in-place lambda
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C11 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C11() : m_i(fg_RunF([this] { fg_Need(m_p); })) {} }; // B TCFunction temporary
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C12 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C12() : m_i(fg_Run([this] { int const *q = m_p; fg_Need(q); })) {} }; // B load into a local
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct C13 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C13() : m_i(fg_Run([p = &m_p] { fg_Need(*p); })) {} }; // B init-capture of the slot's address (also a view) (Assignment 91 item 4: the closure leaves, made while m_p has no value)
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:105: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
struct C14 { DMibStaticStorage int const *m_p = &gc_X; int m_i; C14() : m_i(fg_Run([this] { fg_Need(m_p); })) {} }; // C m_p first
struct C15 { int m_i; DMibStaticStorage int const *m_p = &gc_X; C15() : m_i(fg_Run([this] { (void)this; })) {} }; // W (Assignment 91 item 4: a closure that leaves: what it reads isn't looked at)
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
struct D1 { TCFunction<void ()> m_f; DMibStaticStorage int const *m_p = &gc_X; D1() : m_f([this] { fg_Need(m_p); }) {} }; // reported by both engines (the closure is made before the member it reads): kept, not called
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct D2 { int m_i; DMibStaticStorage int const *m_p = &gc_X; D2() : m_i(fg_RunWC(TWrapC([this] { fg_Need(m_p); }))) {} }; // B wrapper with a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct D3 { int m_i; DMibStaticStorage int const *m_p = &gc_X; D3() : m_i(fg_RunWR(TWrap{[this] { fg_Need(m_p); }})) {} }; // B wrapper by const reference
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct D4 { int m_i; DMibStaticStorage int const *m_p = &gc_X; D4() : m_i(fg_Run(TWrap{[this] { fg_Need(m_p); }}.m_f)) {} }; // B member of a wrapper temporary
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct D5 { TCFunction<void ()> m_f; int m_i; DMibStaticStorage int const *m_p = &gc_X; D5() : m_f([this] { fg_Need(m_p); }), m_i(fg_Run(m_f)) {} }; // B kept, then given to a call
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
struct D6 { TCFunction<void ()> m_f; int m_i; DMibStaticStorage int const *m_p = &gc_X; D6() : m_f([this] { fg_Need(m_p); }), m_i(0) { m_f(); } }; // reported by both engines (the closure is made before the member it reads): called in the body (m_p given)
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is g{{.*}}
