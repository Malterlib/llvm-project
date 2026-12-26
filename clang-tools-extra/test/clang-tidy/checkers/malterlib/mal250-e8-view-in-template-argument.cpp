// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs -isystem %S/Inputs/mal250-system

// DEFINITION-2 0.4.5, 6.1.8: a changeable view of an annotated slot formed in a template argument is given to the
// template. A template of user code is verified as its instantiations, where the view is judged by what is done with
// it. The body of one in a system header isn't verified, and of one with no body here nothing is seen: the view is
// reported where user code names the specialization, however the argument is written. Marks: // W wrong, // C correct.
#include "malterlib-concurrency.h"
#include "malterlib-actor-phase.h"
#include <mal250-e8-system-templates.h>
using namespace NMib::NConcurrency;
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
TV g_pPlain = &gc_C;
struct CHolder { DMibStaticStorage TV m_p = &gc_C; TV m_pPlain = nullptr; };
CHolder g_Holder;
CHolder g_aHolder[2];
struct CView { TV *m_pp; int m_i; };
struct CConstView { TV const *m_pp; };
void fg_Need(DMibStaticStorage TV _p);

// The defect: a local's address in the slot, with no word before.
void w01() { char L = 0; *fg_SystemValue<&g_p>() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w02() { char L = 0; fg_SystemReference<g_p>() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w03() { char L = 0; *TCSystemBox<&g_p>::mc_Value = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:57: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w04() { char L = 0; TCSystemBox<&g_p> Box; *Box.f_Get() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w05() { char L = 0; *gc_SystemValue<&g_p> = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:50: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w06() { char L = 0; *TCSystemAlias<&g_p>().f_Get() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w07() { char L = 0; *CSystemTool().f_Value<&g_p>() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w08() { fg_SystemPack<1, &g_p, &g_pPlain>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
// A member of an object, an element's, and what an argument of class type holds.
void w09() { char L = 0; *fg_SystemValue<&g_Holder.m_p>() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w10() { char L = 0; *fg_SystemValue<&g_aHolder[1].m_p>() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w11() { char L = 0; *fg_SystemValue<CView{&g_p, 1}>().m_pp = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
using CAlias = TCSystemBox<&g_p>; // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
// Given on by a template of user code: found in its instantiation, where it names the other.
template <auto V> auto fg_GivesOn() { return fg_SystemValue<V>(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w12() { char L = 0; *fg_GivesOn<&g_p>() = &L; } // W the body of a function template isn't read where it is named (R355)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can'{{.*}}
// No body here.
template <auto V> TV *fg_Unseen();
void w13() { char L = 0; *fg_Unseen<&g_p>() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
template <auto V> struct TCUnseen { TV *f_Get() const; };
void w14() { char L = 0; *TCUnseen<&g_p>().f_Get() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
// Of user code: judged in the instantiation, and where it is named.
template <auto V> constexpr auto fg_UserValue() { return V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
void w15() { char L = 0; *fg_UserValue<&g_p>() = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can'{{.*}}
template <auto V> TV fg_UserLoads() { return *V; }
void c01() { (void)fg_UserLoads<&g_p>(); } // W as w12: that it only loads is in its body
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can'{{.*}}
// Not a changeable view of an annotated slot.
void c02() { char L = 0; *fg_SystemValue<&g_pPlain>() = &L; } // C
void c03() { (void)fg_SystemValue<static_cast<TV const *>(&g_p)>(); } // C
void c04() { char L = 0; fg_SystemValue<&g_Holder>()->m_pPlain = &L; } // C
void c05() { char L = 0; *fg_SystemValue<&g_Holder.m_pPlain>() = &L; } // C
void c06() { (void)fg_SystemValue<CConstView{&g_p}>(); } // C
void c07() { (void)sizeof(fg_SystemValue<&g_p>()); } // C
void c08() { (void)fg_SystemValue<nullptr>(); (void)fg_SystemValue<1>(); } // C

// The argument of a bound call that is kept: by reference, only an lvalue naming an annotated declaration that is there
// when the call runs (DEFINITION-2 4.2), not a member of a temporary.
struct CApp : CActor { TCFuture<int> f_Do(DMibStaticStorage TV _p); };
struct CS { DMibStaticStorage TV m_p = &gc_C; };
void b01(TCActor<CApp> _Actor) { auto b = _Actor.f_Bind<&CApp::f_Do>(CS{}.m_p); (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void b02(TCActor<CApp> _Actor) { auto b = _Actor.f_Bind<&CApp::f_Do>(g_p); (void)b; } // C
void b03(TCActor<CApp> _Actor) { auto b = _Actor.f_Bind<&CApp::f_Do>(g_Holder.m_p); (void)b; } // C
