// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 2 (F1, the fourth engine audit's var/a1b.cpp): a closure that isn't called in place leaves with
// everything it captures by reference, where it is made; only a lambda called in place is followed (CONTRACTS.md §2.5.0
// after the fourth audit). Every report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Attack 1(b)(c)(d): trivial copies of simple structs holding views; recognised moves; conditionals.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
DMibStaticStorage int const *g_p = &gc_X;
DMibStaticStorage int const *g_q = &gc_X;
int const *g_Plain = nullptr;
void fg_Need(DMibStaticStorage int const *_p);
struct S2 { int const **m_a; int const **m_b; };
struct SN { S2 m_In; int m_i; };
struct SA { int const **m_Arr[2]; };
S2 fg_Ret(S2 _s) { return _s; }
S2 fg_RetDecl(S2 _s);
template <typename T> void fg_Swap(T &_a, T &_b) { T t = _a; _a = _b; _b = t; }
namespace std { template <typename T> void swap(T &_a, T &_b) noexcept { T t = static_cast<T &&>(_a); _a = static_cast<T &&>(_b); _b = static_cast<T &&>(t); } }
// (b)
void b1(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &g_p}; S2 t = s; *t.m_b = _pF; } // B second view
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b2(int const *_pF) { int const *pL = nullptr; SN s{{&pL, &g_p}, 0}; SN t = s; *t.m_In.m_b = _pF; } // B nested
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b3(int const *_pF) { int const *pL = nullptr; SA s{{&pL, &g_p}}; SA t = s; *t.m_Arr[1] = _pF; } // B array in struct
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b4(int const *_pF, int _i) { int const *pL = nullptr; SA s{{&pL, &g_p}}; SA t = s; *t.m_Arr[_i] = _pF; } // B variable index
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b5(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &g_p}; S2 t = fg_Ret(s); *t.m_b = _pF; } // B through a call returning by value (leaves at the call)
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void b6(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &g_p}; S2 t = fg_RetDecl(s); *t.m_b = _pF; } // B declaration only
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void b7(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &pL}; S2 u{&g_p, &g_p}; fg_Swap(s, u); *s.m_a = _pF; } // B swap
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:97: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void b8(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &pL}; S2 u{&g_p, &g_p}; std::swap(s, u); *s.m_a = _pF; } // B std::swap
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:99: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void b9(int const *_pF, bool _b) { int const *pL = nullptr; S2 s{&pL, &pL}; S2 u{&g_p, &g_p}; S2 t = _b ? s : u; *t.m_a = _pF; } // B conditional of two structs
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:123: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b10(int const *_pF, bool _b) { int const *pL = nullptr; S2 s{&pL, &pL}; S2 u{&g_p, &g_p}; S2 t{}; t = _b ? s : u; *t.m_b = _pF; } // B assignment
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:129: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b11(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &pL}; S2 u{&g_p, &g_p}; s = u; *s.m_b = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b12(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &pL}; S2 u{&g_p, &g_p}; s.m_a = u.m_b; *s.m_a = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b13(int const *_pF) { int const *pL = nullptr; S2 Arr[2] = {{&pL, &pL}, {&g_p, &g_p}}; S2 t = Arr[1]; *t.m_a = _pF; } // B array of structs
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b14(int const *_pF, int _i) { int const *pL = nullptr; S2 Arr[2] = {{&pL, &pL}, {&g_p, &g_p}}; S2 t = Arr[_i]; *t.m_a = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:126: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b15(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &g_p}; S2 t = static_cast<S2 &&>(s); *t.m_b = _pF; } // B xvalue
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b16(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &g_p}; S2 const &r = s; S2 t = r; *t.m_b = _pF; } // B via const ref binding (taken)
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b17(int const *_pF) { int const *pL = nullptr; S2 s{&pL, &g_p}; S2 t{s}; *t.m_b = _pF; } // B brace copy
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b18(int const *_pF) { S2 s{&g_p, &g_p}; S2 t = [&] { return s; }(); *t.m_b = _pF; } // B in place lambda return
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void b19(int const *_pF) { S2 s{&g_p, &g_p}; auto [a, b] = s; *b = _pF; (void)a; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// (c) recognised moves
namespace NOther { template <typename T> T &&fg_Move(T &_v) { static T *s_pSaved; s_pSaved = &_v; return static_cast<T &&>(_v); } }
int const ***g_pppLeak;
namespace NOther2 { inline int const **&&fg_Move(int const **&_v) { g_pppLeak = &_v; return static_cast<int const **&&>(_v); } }
void c1(int const *_pF) { int const **pp = &g_p; int const **q = NMib::fg_Move(pp); *q = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void c2(int const *_pF) { int const **pp = &g_p; int const **q = NOther::fg_Move(pp); *q = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:82: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:92: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void c3(int const *_pF) { int const **pp = &g_p; int const **q = NOther2::fg_Move(pp); (void)q; *(*g_pppLeak) = _pF; } // B: the user fg_Move leaks pp's address
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:83: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c4(int const *_pF) { int const **pp = &g_p; int const **&&r = NOther2::fg_Move(pp); *r = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:68: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-4]]:85: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-5]]:95: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
int const **fg_Move(int const **_p, int const *_pF);
void c5(int const *_pF) { int const **q = ::fg_Move(&g_p, _pF); (void)q; } // B a global fg_Move that is a plain function with two parameters: view leaves into it
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:53: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void c6(int const *_pF) { int const **pp = &g_p; int const **q = static_cast<int const **&&>(pp); *q = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void c7(int const *_pF) { int const **pp = &g_p; int const **q = NMib::fg_Forward<int const **&>(pp); *q = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// (d) conditionals
void d1(int const *_pF, bool _b) { int const *pL = nullptr; int const **pp = _b ? &g_p : &pL; *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void d2(int const *_pF, bool _b) { int const **pp = _b ? &g_p : &g_q; *pp = _pF; } // B both g_p and g_q sinks
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:77: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void d3(int const *_pF, bool _b) { int const **pp = _b ? &g_Plain : &g_q; *pp = _pF; } // B g_q sink
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void d4(int const *_pF, bool _b) { (_b ? g_Plain : g_q) = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void d5(int const *_pF, bool _b, bool _c) { int const *pL = nullptr; int const **pp = _b ? &pL : (_c ? &g_Plain : &g_q); *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void d6(int const *_pF, bool _b) { int const *pL = nullptr; int const *&r = _b ? pL : g_q; r = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void d7(int const *_pF, bool _b) { int const *pL = nullptr; int const **pp = &pL; int const **qq = &g_q; (_b ? pp : qq)[0] = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
void d8(int const *_pF, bool _b) { int const *pL = nullptr; int const **pp = &pL; if (_b) pp = &g_q; *pp = _pF; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
