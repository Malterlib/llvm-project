// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// What a helper's own parameter holds is what the calls give only where the helper just reads it: changed by another name, its address or a call, the values are not told.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-concurrency.h"
struct CObj { int f_Get() const; int m_n; }; extern bool g_b; inline CObj *g_p; inline CObj *g_q; void fg_May(); extern int g_n; using FF = NMib::NFunction::TCFunction<void ()>; inline FF g_f; template <typename F> void fg_Un(F const &_f) { }
using CMap = NMib::NContainer::TCMap<int, int>; void fg_KeepO(DMibKeepsArgument CObj const &_o); struct CV { CObj *m_p = nullptr; }; inline CV g_V;
void fg_Set(CObj *&_r, CObj *_s); void fg_SetP(CObj **_p, CObj *_s); void fg_Look(CObj *const &_p); void fg_LookP(CObj *const *_p); struct CH { CObj **m_p; };
void byaddr_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { CObj **pp = &_s; *pp = _t; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:185: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void byref_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { CObj *&x = _s; x = _t; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:180: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void undecl_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { fg_Set(_s, _t); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:174: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:174: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void undeclp_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { fg_SetP(&_s, _t); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:177: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:177: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void inner_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { auto i = [&] { _s = _t; }; i(); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:189: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void innerref_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { auto i = [&x = _s, _t] { x = _t; }; i(); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:201: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void innerlent_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { auto i = [](CObj *&_x, CObj *_y) { _x = _y; }; i(_s, _t); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:219: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void member_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { CH h{&_s}; *h.m_p = _t; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:182: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void cond_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { (g_b ? _s : _t) = _t; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void comma_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { (g_n, _s) = _t; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:173: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void cast_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { const_cast<CObj *&>(_s) = _t; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:186: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void swap_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { __builtin_memcpy(&_s, &_t, sizeof(_s)); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:196: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:196: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void asm_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { asm("" : "+r"(_s) : "r"(_t)); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:185: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:185: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void byname_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { _s = _t; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:167: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void step_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { ++_s; --_s; _s = _t; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:177: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void loop_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { for (_s = _t; g_b;) break; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:183: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void look_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { fg_Look(_s); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // known false, as on the pushed head: C
// CHECK-MESSAGES: :[[@LINE-1]]:169: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:169: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void lookp_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { fg_LookP(&_s); _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // known false, as on the pushed head: C
// CHECK-MESSAGES: :[[@LINE-1]]:172: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:172: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void read_l() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { g_n = _s ? 1 : 0; _r = _s; }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // C
void byaddr_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { CObj **pp = &_s; *pp = _t; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:246: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:246: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void byref_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { CObj *&x = _s; x = _t; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:241: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:241: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void undecl_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { fg_Set(_s, _t); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:235: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:235: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void undeclp_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { fg_SetP(&_s, _t); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:238: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:238: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void inner_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { auto i = [&] { _s = _t; }; i(); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:250: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void innerref_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { auto i = [&x = _s, _t] { x = _t; }; i(); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:262: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:262: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void innerlent_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { auto i = [](CObj *&_x, CObj *_y) { _x = _y; }; i(_s, _t); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:280: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void member_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { CH h{&_s}; *h.m_p = _t; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:243: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:243: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void cond_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { (g_b ? _s : _t) = _t; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:239: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:239: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void comma_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { (g_n, _s) = _t; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:234: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:234: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void cast_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { const_cast<CObj *&>(_s) = _t; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:247: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:247: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void swap_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { __builtin_memcpy(&_s, &_t, sizeof(_s)); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:257: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:257: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void asm_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { asm("" : "+r"(_s) : "r"(_t)); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:246: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:246: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void byname_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { _s = _t; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:228: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void step_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { ++_s; --_s; _s = _t; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:238: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void loop_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { for (_s = _t; g_b;) break; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:244: warning: 'S' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void look_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { fg_Look(_s); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // known false, as on the pushed head: C
// CHECK-MESSAGES: :[[@LINE-1]]:230: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:230: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void lookp_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { fg_LookP(&_s); _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // known false, as on the pushed head: C
// CHECK-MESSAGES: :[[@LINE-1]]:233: warning: 'S' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:233: warning: 'p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
void read_n() { auto k = [](CObj *&_r, CObj *_s, CObj *_t) { g_n = _s ? 1 : 0; _r = _s; }; auto m = [&] { CObj *z = nullptr; k(z, nullptr, nullptr); }; { CObj S; CObj *p = nullptr; auto l = [&] { k(p, nullptr, &S); return p; }; g_q = l(); } } // C
