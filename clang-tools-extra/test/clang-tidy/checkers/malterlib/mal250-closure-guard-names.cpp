// Which makers of a guard are taken not to run the closure: declared to keep it, or the framework scope exits, by their whole
// qualified names (ScopeExitHelpers), not by a name that starts so, of another namespace or of a member.
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
void Use(int);
thread_local int t_V; extern int *g_p; bool B();
struct CTimed { ~CTimed(); int m_Start = 0; };
template <typename F> CTimed fg_OnScopeExitNow(F &&_f) { CTimed T; _f(); return T; }
namespace NMine { template <typename F> CTimed fg_OnScopeExit(F &&_f) { CTimed T; _f(); return T; } struct CH { template <typename F> CTimed operator / (F &&_f) const { CTimed T; _f(); return T; } }; extern CH const g_OnScopeExit; extern CH const g_OnScopeExitNow; extern CH const g_Timer; struct COnScopeExitHelper { template <typename F> CTimed operator / (F &&_f) const { CTimed T; _f(); return T; } }; extern COnScopeExitHelper const g_Run; }
struct CSt { template <typename F> static CTimed fg_OnScopeExit(F &&_f) { CTimed T; _f(); return T; } template <typename F> CTimed fg_OnScopeExitOf(F &&_f) const { CTimed T; _f(); return T; } }; extern CSt const g_St;
template <typename F> DMibKeepsGivenFunction CTimed fg_Keeps(F &&_f);
template <typename F> CTimed fg_Undecl(F &&_f);
template <typename F> CTimed fg_IP(DMibRunsGivenFunctionInPlace F &&_f);
struct CCtor { template <typename F> CCtor(F &&_f) { _f(); } ~CCtor(); };
struct CCtorU { template <typename F> CCtorU(F &&_f); ~CCtorU(); };
struct CTwo { template <typename F, typename G> CTwo(F &&_f, G &&_g) { _f(); _g(); } ~CTwo(); };

void fg_g1() { int *p = nullptr; auto G = fg_OnScopeExitNow([&] { p = &t_V; }); g_p = p; } // wrong: a name that starts so, direct
// CHECK: :[[@LINE-1]]:87: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g2() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_OnScopeExitNow([&] { X(); }); g_p = p; } // wrong: a name that starts so, one way
// CHECK: :[[@LINE-1]]:110: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g3() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_OnScopeExitNow([&] { A1(); A2(); }); g_p = p; } // wrong: a name that starts so, diamond
// CHECK: :[[@LINE-1]]:165: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g4() { int *p = nullptr; auto G = NMine::fg_OnScopeExit([&] { p = &t_V; }); g_p = p; } // wrong: the name in another namespace, direct
// CHECK: :[[@LINE-1]]:91: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g5() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = NMine::fg_OnScopeExit([&] { X(); }); g_p = p; } // wrong: the name in another namespace, one way
// CHECK: :[[@LINE-1]]:114: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g6() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = NMine::fg_OnScopeExit([&] { A1(); A2(); }); g_p = p; } // wrong: the name in another namespace, diamond
// CHECK: :[[@LINE-1]]:169: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g7() { int *p = nullptr; auto G = NMine::g_OnScopeExit / [&] { p = &t_V; }; g_p = p; } // wrong: the operator, another namespace, direct
// CHECK: :[[@LINE-1]]:91: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g8() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = NMine::g_OnScopeExit / [&] { X(); }; g_p = p; } // wrong: the operator, another namespace, one way
// CHECK: :[[@LINE-1]]:114: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g9() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = NMine::g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } // wrong: the operator, another namespace, diamond
// CHECK: :[[@LINE-1]]:169: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g10() { int *p = nullptr; auto G = NMine::g_OnScopeExitNow / [&] { p = &t_V; }; g_p = p; } // wrong: the operator, a name that starts so, direct
// CHECK: :[[@LINE-1]]:95: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g11() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = NMine::g_OnScopeExitNow / [&] { X(); }; g_p = p; } // wrong: the operator, a name that starts so, one way
// CHECK: :[[@LINE-1]]:118: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g12() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = NMine::g_OnScopeExitNow / [&] { A1(); A2(); }; g_p = p; } // wrong: the operator, a name that starts so, diamond
// CHECK: :[[@LINE-1]]:173: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g13() { int *p = nullptr; auto G = NMine::g_Timer / [&] { p = &t_V; }; g_p = p; } // wrong: the operator, another name, direct
// CHECK: :[[@LINE-1]]:86: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g14() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = NMine::g_Timer / [&] { X(); }; g_p = p; } // wrong: the operator, another name, one way
// CHECK: :[[@LINE-1]]:109: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g15() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = NMine::g_Timer / [&] { A1(); A2(); }; g_p = p; } // wrong: the operator, another name, diamond
// CHECK: :[[@LINE-1]]:164: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g16() { int *p = nullptr; auto G = NMine::g_Run / [&] { p = &t_V; }; g_p = p; } // wrong: the operator, a class of the name in another namespace, direct
// CHECK: :[[@LINE-1]]:84: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g17() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = NMine::g_Run / [&] { X(); }; g_p = p; } // wrong: the operator, a class of the name in another namespace, one way
// CHECK: :[[@LINE-1]]:107: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g18() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = NMine::g_Run / [&] { A1(); A2(); }; g_p = p; } // wrong: the operator, a class of the name in another namespace, diamond
// CHECK: :[[@LINE-1]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g19() { int *p = nullptr; auto G = CSt::fg_OnScopeExit([&] { p = &t_V; }); g_p = p; } // wrong: a static member of the name, direct
// CHECK: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g20() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = CSt::fg_OnScopeExit([&] { X(); }); g_p = p; } // wrong: a static member of the name, one way
// CHECK: :[[@LINE-1]]:113: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g21() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = CSt::fg_OnScopeExit([&] { A1(); A2(); }); g_p = p; } // wrong: a static member of the name, diamond
// CHECK: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g22() { int *p = nullptr; auto G = g_St.fg_OnScopeExitOf([&] { p = &t_V; }); g_p = p; } // wrong: a member whose name starts so, direct
// CHECK: :[[@LINE-1]]:92: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g23() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = g_St.fg_OnScopeExitOf([&] { X(); }); g_p = p; } // wrong: a member whose name starts so, one way
// CHECK: :[[@LINE-1]]:115: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g24() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = g_St.fg_OnScopeExitOf([&] { A1(); A2(); }); g_p = p; } // wrong: a member whose name starts so, diamond
// CHECK: :[[@LINE-1]]:170: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g25() { int *p = nullptr; auto G = fg_Keeps([&] { p = &t_V; }); g_p = p; } // right: declared to keep, direct
void fg_g26() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_Keeps([&] { X(); }); g_p = p; } // right: declared to keep, one way
void fg_g27() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_Keeps([&] { A1(); A2(); }); g_p = p; } // right: declared to keep, diamond
void fg_g28() { int *p = nullptr; auto G = fg_Undecl([&] { p = &t_V; }); g_p = p; } // wrong: declares nothing, not seen, direct
// CHECK: :[[@LINE-1]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g29() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_Undecl([&] { X(); }); g_p = p; } // wrong: declares nothing, not seen, one way
// CHECK: :[[@LINE-1]]:103: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g30() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_Undecl([&] { A1(); A2(); }); g_p = p; } // wrong: declares nothing, not seen, diamond
// CHECK: :[[@LINE-1]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g31() { int *p = nullptr; auto G = fg_IP([&] { p = &t_V; }); g_p = p; } // wrong: declared in place, not seen, direct
// CHECK: :[[@LINE-1]]:76: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g32() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_IP([&] { X(); }); g_p = p; } // wrong: declared in place, not seen, one way
// CHECK: :[[@LINE-1]]:99: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g33() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_IP([&] { A1(); A2(); }); g_p = p; } // wrong: declared in place, not seen, diamond
// CHECK: :[[@LINE-1]]:154: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g34() { int *p = nullptr; auto G = NMib::g_OnScopeExit / [&] { p = &t_V; }; g_p = p; } // right: the scope exit, direct
void fg_g35() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = NMib::g_OnScopeExit / [&] { X(); }; g_p = p; } // right: the scope exit, one way
void fg_g36() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = NMib::g_OnScopeExit / [&] { A1(); A2(); }; g_p = p; } // right: the scope exit, diamond
void fg_g37() { int *p = nullptr; auto G = NMib::fg_OnScopeExit([&] { p = &t_V; }); g_p = p; } // right: the scope exit function, direct
void fg_g38() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = NMib::fg_OnScopeExit([&] { X(); }); g_p = p; } // right: the scope exit function, one way
void fg_g39() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = NMib::fg_OnScopeExit([&] { A1(); A2(); }); g_p = p; } // right: the scope exit function, diamond
void fg_g40() { int *p = nullptr; CCtor G([&] { p = &t_V; }); g_p = p; } // wrong: a constructor (CCtor), direct
// CHECK: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:69: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g41() { int *p = nullptr; auto X = [&] { p = &t_V; }; CCtor G([&] { X(); }); g_p = p; } // wrong: a constructor (CCtor), one way
// CHECK: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:92: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g42() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; CCtor G([&] { A1(); A2(); }); g_p = p; } // wrong: a constructor (CCtor), diamond
// CHECK: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:147: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g43() { int *p = nullptr; CCtorU G([&] { p = &t_V; }); g_p = p; } // wrong: a constructor (CCtorU), direct
// CHECK: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:70: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g44() { int *p = nullptr; auto X = [&] { p = &t_V; }; CCtorU G([&] { X(); }); g_p = p; } // wrong: a constructor (CCtorU), one way
// CHECK: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:93: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g45() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; CCtorU G([&] { A1(); A2(); }); g_p = p; } // wrong: a constructor (CCtorU), diamond
// CHECK: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:148: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g46() { int *p = nullptr; CTwo G([&] { p = &t_V; }, [] {}); g_p = p; } // wrong: two given, direct
// CHECK: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:75: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g47() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = NMib::g_OnScopeExit / Z; auto K = fg_IP(Z); g_p = p; } // wrong: a scope exit and then one that runs it, direct
// CHECK: :[[@LINE-1]]:122: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g48() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto K = fg_IP(Z); auto G = NMib::g_OnScopeExit / Z; g_p = p; } // wrong: the other order, direct
// CHECK: :[[@LINE-1]]:122: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g49() { int *p = nullptr; { auto G = NMib::g_OnScopeExit / [&] { p = &t_V; }; } g_p = p; } // wrong: after the scope exit, direct
// CHECK: :[[@LINE-1]]:95: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g50() { int *p = nullptr; auto X = [&] { p = &t_V; }; CTwo G([&] { X(); }, [] {}); g_p = p; } // wrong: two given, one way
// CHECK: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:98: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g51() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto Z = [&] { X(); }; auto G = NMib::g_OnScopeExit / Z; auto K = fg_IP(Z); g_p = p; } // wrong: a scope exit and then one that runs it, one way
// CHECK: :[[@LINE-1]]:145: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g52() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto Z = [&] { X(); }; auto K = fg_IP(Z); auto G = NMib::g_OnScopeExit / Z; g_p = p; } // wrong: the other order, one way
// CHECK: :[[@LINE-1]]:145: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g53() { int *p = nullptr; auto X = [&] { p = &t_V; }; { auto G = NMib::g_OnScopeExit / [&] { X(); }; } g_p = p; } // wrong: after the scope exit, one way
// CHECK: :[[@LINE-1]]:118: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g54() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; CTwo G([&] { A1(); A2(); }, [] {}); g_p = p; } // wrong: two given, diamond
// CHECK: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the capture of 'p'
// CHECK: :[[@LINE-2]]:153: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g55() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = NMib::g_OnScopeExit / Z; auto K = fg_IP(Z); g_p = p; } // wrong: a scope exit and then one that runs it, diamond
// CHECK: :[[@LINE-1]]:200: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g56() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto K = fg_IP(Z); auto G = NMib::g_OnScopeExit / Z; g_p = p; } // wrong: the other order, diamond
// CHECK: :[[@LINE-1]]:200: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_g57() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; { auto G = NMib::g_OnScopeExit / [&] { A1(); A2(); }; } g_p = p; } // wrong: after the scope exit, diamond
// CHECK: :[[@LINE-1]]:173: warning: a pointer to thread-local data is stored in the variable 'g_p'
namespace NMib { template <typename t_FFunction> COnScopeExit fg_OnScopeExit(t_FFunction &&_fFunction) { return {}; } }
template <typename F> CTimed fg_Keeps(F &&_f) { return {}; } template <typename F> CTimed fg_Undecl(F &&_f) { _f(); return {}; } template <typename F> CTimed fg_IP(F &&_f) { _f(); return {}; } template <typename F> CCtorU::CCtorU(F &&_f) { _f(); }
