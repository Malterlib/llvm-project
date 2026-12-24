// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// A closure that runs in place puts the address of a local into an element of another local, which a function gives by its declaration
// (DMibReturnsPart()): kept there when nothing goes on with the container; reported when that leaves. W is a defect, C is right.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
#ifndef DMibWaitsForCompletion
#define DMibWaitsForCompletion [[clang::annotate("malterlib-waits-for-completion")]]
#endif
using NMib::fg_Move; bool fg_B(); void fg_Nop();
template <typename F> decltype(auto) fg_InPlace(DMibRunsGivenFunctionInPlace F &&_f) { return _f(); }
template <typename F> decltype(auto) fg_InPlacePointer(DMibRunsGivenFunctionInPlace F *_f) { return (*_f)(); }
struct CErased { template <typename F> requires requires (F &_g) { _g(); } CErased(DMibKeepsArgument F &&_f) { (void)_f; } CErased(CErased const &); ~CErased(); void *m_p; }; inline CErased g_fKept = [] { };
struct CWaited { DMibWaitsForCompletion int f_Wait(); }; template <typename F> CWaited fg_Before(DMibRunsGivenFunctionBeforeCompletion F &&_f) { _f(); return {}; } CWaited fg_OtherWaited();
struct CElem { CElem *m_pParent; }; struct CElemMap { CElemMap(); CElemMap(CElemMap const &); ~CElemMap(); CElemMap &operator = (CElemMap const &); DMibReturnsPart() CElem &operator [] (int _i); CElem **m_p; };
struct CElemPtrMap { CElemPtrMap(); CElemPtrMap(CElemPtrMap const &); ~CElemPtrMap(); DMibReturnsPart() CElem **f_Find(int _i); CElem **m_p; };
inline CElemMap g_Map; inline CElemPtrMap g_PMap; inline CElem *g_pEl; inline CElem g_El; template <typename T> void fg_KeepsMap(DMibKeepsArgument T const &_m) { g_Map = _m; } void fg_Read(CElem const *_p);
// Nothing goes on.
void n01() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(); } // C nothing goes on, just called
void n02() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; ((void)0, l1)(); } // C nothing goes on, called after a comma
void n03() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (fg_B() ? l1 : l1)(); } // C nothing goes on, called in a conditional
void n04() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_Move(l1)(); } // C nothing goes on, moved and called
void n05() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); } // C nothing goes on, tested and called
void n06() { CElemMap Builds; CElemMap Rules; [&](auto &&_g) -> decltype(auto) { return _g(); }([&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }); } // C nothing goes on, given to a closure called there
void n07() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; auto m1 = [&, i1 = l1]() mutable -> decltype(auto) { return i1(); }; m1(); } // C nothing goes on, captured in another
void n08() { CElemMap Builds; CElemMap Rules; auto l1 = [&](auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(l1); } // C nothing goes on, given itself
void n09() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlacePointer(&l1); } // C nothing goes on, run by its address
void n10() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlace(fg_Move(l1)); } // C nothing goes on, moved to what runs it
void n11() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (void)(fg_B() ? fg_Before(fg_Move(l1)) : fg_OtherWaited()).f_Wait(); } // C nothing goes on, waited for in a conditional
void n12() { CElemMap Builds; CElemMap Rules; auto l1 = [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); } // C nothing goes on, with an explicit object
// Copied to a global.
void n13() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(); g_Map = Builds; } // W copied to a global, just called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n14() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; ((void)0, l1)(); g_Map = Builds; } // W copied to a global, called after a comma
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n15() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (fg_B() ? l1 : l1)(); g_Map = Builds; } // W copied to a global, called in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n16() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_Move(l1)(); g_Map = Builds; } // W copied to a global, moved and called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n17() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_Map = Builds; } // W copied to a global, tested and called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n18() { CElemMap Builds; CElemMap Rules; [&](auto &&_g) -> decltype(auto) { return _g(); }([&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }); g_Map = Builds; } // W copied to a global, given to a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n19() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; auto m1 = [&, i1 = l1]() mutable -> decltype(auto) { return i1(); }; m1(); g_Map = Builds; } // W copied to a global, captured in another
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n20() { CElemMap Builds; CElemMap Rules; auto l1 = [&](auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(l1); g_Map = Builds; } // W copied to a global, given itself
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n21() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlacePointer(&l1); g_Map = Builds; } // W copied to a global, run by its address
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n22() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlace(fg_Move(l1)); g_Map = Builds; } // W copied to a global, moved to what runs it
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n23() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (void)(fg_B() ? fg_Before(fg_Move(l1)) : fg_OtherWaited()).f_Wait(); g_Map = Builds; } // W copied to a global, waited for in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n24() { CElemMap Builds; CElemMap Rules; auto l1 = [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_Map = Builds; } // W copied to a global, with an explicit object
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
// Returned.
CElemMap n25() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(); return Builds; } // W returned, just called
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n26() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; ((void)0, l1)(); return Builds; } // W returned, called after a comma
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n27() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (fg_B() ? l1 : l1)(); return Builds; } // W returned, called in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n28() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_Move(l1)(); return Builds; } // W returned, moved and called
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n29() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); return Builds; } // W returned, tested and called
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n30() { CElemMap Builds; CElemMap Rules; [&](auto &&_g) -> decltype(auto) { return _g(); }([&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }); return Builds; } // W returned, given to a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:164: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n31() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; auto m1 = [&, i1 = l1]() mutable -> decltype(auto) { return i1(); }; m1(); return Builds; } // W returned, captured in another
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n32() { CElemMap Builds; CElemMap Rules; auto l1 = [&](auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(l1); return Builds; } // W returned, given itself
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n33() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlacePointer(&l1); return Builds; } // W returned, run by its address
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n34() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlace(fg_Move(l1)); return Builds; } // W returned, moved to what runs it
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n35() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (void)(fg_B() ? fg_Before(fg_Move(l1)) : fg_OtherWaited()).f_Wait(); return Builds; } // W returned, waited for in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:124: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n36() { CElemMap Builds; CElemMap Rules; auto l1 = [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); return Builds; } // W returned, with an explicit object
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
// Given to a keeper.
void n37() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(); fg_KeepsMap(Builds); } // W given to a keeper, just called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n38() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; ((void)0, l1)(); fg_KeepsMap(Builds); } // W given to a keeper, called after a comma
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n39() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (fg_B() ? l1 : l1)(); fg_KeepsMap(Builds); } // W given to a keeper, called in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n40() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_Move(l1)(); fg_KeepsMap(Builds); } // W given to a keeper, moved and called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n41() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); fg_KeepsMap(Builds); } // W given to a keeper, tested and called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n42() { CElemMap Builds; CElemMap Rules; [&](auto &&_g) -> decltype(auto) { return _g(); }([&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }); fg_KeepsMap(Builds); } // W given to a keeper, given to a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n43() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; auto m1 = [&, i1 = l1]() mutable -> decltype(auto) { return i1(); }; m1(); fg_KeepsMap(Builds); } // W given to a keeper, captured in another
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n44() { CElemMap Builds; CElemMap Rules; auto l1 = [&](auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(l1); fg_KeepsMap(Builds); } // W given to a keeper, given itself
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n45() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlacePointer(&l1); fg_KeepsMap(Builds); } // W given to a keeper, run by its address
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n46() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlace(fg_Move(l1)); fg_KeepsMap(Builds); } // W given to a keeper, moved to what runs it
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n47() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (void)(fg_B() ? fg_Before(fg_Move(l1)) : fg_OtherWaited()).f_Wait(); fg_KeepsMap(Builds); } // W given to a keeper, waited for in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n48() { CElemMap Builds; CElemMap Rules; auto l1 = [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); fg_KeepsMap(Builds); } // W given to a keeper, with an explicit object
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
// Its element's pointer read out.
void n49() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, just called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n50() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; ((void)0, l1)(); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, called after a comma
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n51() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (fg_B() ? l1 : l1)(); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, called in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n52() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_Move(l1)(); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, moved and called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n53() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, tested and called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n54() { CElemMap Builds; CElemMap Rules; [&](auto &&_g) -> decltype(auto) { return _g(); }([&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, given to a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n55() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; auto m1 = [&, i1 = l1]() mutable -> decltype(auto) { return i1(); }; m1(); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, captured in another
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n56() { CElemMap Builds; CElemMap Rules; auto l1 = [&](auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(l1); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, given itself
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n57() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlacePointer(&l1); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, run by its address
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n58() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlace(fg_Move(l1)); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, moved to what runs it
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n59() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (void)(fg_B() ? fg_Before(fg_Move(l1)) : fg_OtherWaited()).f_Wait(); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, waited for in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n60() { CElemMap Builds; CElemMap Rules; auto l1 = [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_pEl = Builds[0].m_pParent; } // W its element's pointer read out, with an explicit object
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
// Captured by one that leaves.
void n61() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, just called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n62() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; ((void)0, l1)(); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, called after a comma
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n63() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (fg_B() ? l1 : l1)(); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, called in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n64() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_Move(l1)(); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, moved and called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n65() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, tested and called
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n66() { CElemMap Builds; CElemMap Rules; [&](auto &&_g) -> decltype(auto) { return _g(); }([&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, given to a closure called there
// CHECK-MESSAGES: :[[@LINE-1]]:160: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n67() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; auto m1 = [&, i1 = l1]() mutable -> decltype(auto) { return i1(); }; m1(); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, captured in another
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n68() { CElemMap Builds; CElemMap Rules; auto l1 = [&](auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(l1); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, given itself
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n69() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlacePointer(&l1); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, run by its address
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n70() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlace(fg_Move(l1)); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, moved to what runs it
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n71() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (void)(fg_B() ? fg_Before(fg_Move(l1)) : fg_OtherWaited()).f_Wait(); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, waited for in a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n72() { CElemMap Builds; CElemMap Rules; auto l1 = [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_fKept = [Builds]() mutable { fg_Read(Builds[0].m_pParent); }; } // W captured by one that leaves, with an explicit object
// CHECK-MESSAGES: :[[@LINE-1]]:132: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
// The view of an older one.
void n73() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(); } // C the view of an older one, just called
void n74() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; ((void)0, l1)(); } // C the view of an older one, called after a comma
void n75() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (fg_B() ? l1 : l1)(); } // C the view of an older one, called in a conditional
void n76() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_Move(l1)(); } // C the view of an older one, moved and called
void n77() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); } // C the view of an older one, tested and called
void n78() { CElemMap Rules; CElemMap Builds; [&](auto &&_g) -> decltype(auto) { return _g(); }([&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }); } // C the view of an older one, given to a closure called there
void n79() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; auto m1 = [&, i1 = l1]() mutable -> decltype(auto) { return i1(); }; m1(); } // C the view of an older one, captured in another
void n80() { CElemMap Rules; CElemMap Builds; auto l1 = [&](auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; l1(l1); } // C the view of an older one, given itself
void n81() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlacePointer(&l1); } // C the view of an older one, run by its address
void n82() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fg_InPlace(fg_Move(l1)); } // C the view of an older one, moved to what runs it
void n83() { CElemMap Rules; CElemMap Builds; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; (void)(fg_B() ? fg_Before(fg_Move(l1)) : fg_OtherWaited()).f_Wait(); } // C the view of an older one, waited for in a conditional
void n84() { CElemMap Rules; CElemMap Builds; auto l1 = [&](this auto &&) { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); } // C the view of an older one, with an explicit object
// The closure has its own copy: what goes on with that decides.
void n85() { CElemMap Builds; CElemMap Rules; auto l1 = [&, Builds]() mutable { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); } // C nothing goes on
void n86() { CElemMap Builds; CElemMap Rules; auto l1 = [&, Builds]() mutable { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_Map = Builds; } // C only the one outside is copied out
void n87() { CElemMap Builds; CElemMap Rules; auto l1 = [&, Builds]() mutable { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; g_Map = Builds; }; if (&l1 != nullptr) fg_Nop(); l1(); } // W its copy is copied out
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n88() { CElemMap Builds; CElemMap Rules; auto l1 = [&, Builds]() mutable { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; g_pEl = Builds[0].m_pParent; }; if (&l1 != nullptr) fg_Nop(); l1(); } // W its copy's element's pointer read out
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n89() { CElemMap Builds; CElemMap Rules; auto l1 = [&, Builds]() mutable { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; fg_KeepsMap(Builds); }; if (&l1 != nullptr) fg_Nop(); l1(); } // W its copy is given to a keeper
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
CElemMap n90() { CElemMap Builds; CElemMap Rules; auto l1 = [&, Builds]() mutable { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; return Builds; }; if (&l1 != nullptr) fg_Nop(); return l1(); } // W its copy is returned, and that
// CHECK-MESSAGES: :[[@LINE-1]]:140: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n91() { CElemMap Builds; CElemMap Rules; auto &B = Builds[0]; auto l1 = [&, Builds]() mutable { B.m_pParent = &Rules[0]; (void)Builds; }; if (&l1 != nullptr) fg_Nop(); l1(); g_Map = Builds; } // W the element is of the one outside
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n92() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto l2 = [&, Builds]() mutable { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l2 != nullptr) fg_Nop(); l2(); }; if (&l1 != nullptr) fg_Nop(); l1(); g_Map = Builds; } // C a copy in an inner closure
void n93() { CElemMap Builds; CElemMap Rules; auto l1 = [&, Builds]() mutable { auto l2 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l2 != nullptr) fg_Nop(); l2(); g_Map = Builds; }; if (&l1 != nullptr) fg_Nop(); l1(); } // W by an inner closure into the copy, copied out
// CHECK-MESSAGES: :[[@LINE-1]]:154: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
// Other shapes.
void n94() { CElemMap Builds; CElem R; auto l1 = [&]() { Builds[0].m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_Map = Builds; } // W a plain local viewed by an element
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'R' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void n95() { CElemMap Builds; CElem R; auto l1 = [&]() { Builds[0].m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); } // C that stays
void n96() { CElemPtrMap Builds; CElem R; auto l1 = [&]() { *Builds.f_Find(0) = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); g_PMap = Builds; } // W a container of pointers
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'R' ends with its scope, but what refers to it is kept here {{.*}}
void n97() { CElemPtrMap Builds; CElem R; auto l1 = [&]() { *Builds.f_Find(0) = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); } // W a class that writes the pointer type itself and a destructor: that can read what they point to (R319)
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'R' ends with its scope, but what refers to it is kept here {{.*}}
void n98() { CElemMap Builds; CElemMap Rules; CElemMap Other; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; if (&l1 != nullptr) fg_Nop(); l1(); Other = Builds; g_Map = Other; } // W through another local
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
void n99() { CElemMap Builds; auto l1 = [&]() { CElem *pP = nullptr; for (int i = 0; i < 3; ++i) { auto &G = Builds[i]; G.m_pParent = pP; pP = &G; } }; if (&l1 != nullptr) fg_Nop(); l1(); } // C elements that refer to each other
void n100() { CElemMap Builds; auto l1 = [&, c = &Builds]() mutable { CElem *pP = nullptr; for (int i = 0; i < 3; ++i) { auto &G = (*c)[i]; G.m_pParent = pP; pP = &G; } }; if (&l1 != nullptr) fg_Nop(); l1(); } // C the same through a pointer
void n101() { CElemMap Builds; auto l1 = [&]() { Builds[0].m_pParent = &Builds[1]; }; if (&l1 != nullptr) fg_Nop(); l1(); g_Map = Builds; } // W elements that refer to each other, copied out
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'Builds' ends with its scope, but a view of it (its address, a reference to it or to a part of {{.*}}
void n102() { CElemMap Builds; CElem R; Builds[0].m_pParent = &R; g_Map = Builds; } // known, a DEFECT that is silent: written directly
void n103() { CElemMap Builds; CElemMap Rules; auto l1 = [&]() { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; g_Map = Builds; if (&l1 != nullptr) fg_Nop(); l1(); } // known, right but reported: copied out before the closure runs
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of i{{.*}}
