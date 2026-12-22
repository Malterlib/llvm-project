// A function that runs the closure it is given at once and returns an object with a destructor: that object is taken as a
// guard of the closure, and what makes it runs it too (CLocalFlow::callsOf). The closure reached one way, two or three.
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
void Use(int);
thread_local int t_V; TCFuture<int> fg_W(); extern int *g_p; bool B(); extern int g_V;
struct CTimed { ~CTimed(); int m_Start = 0; }; // an object whose destructor isn't seen
struct CTimedSeen { ~CTimedSeen() { f_Stop(); } void f_Stop(); int m_Start = 0; };
struct CPlain { int m_Start = 0; };
template <typename F> CTimed fg_Timed(F &&_f) { CTimed T; _f(); return T; }
template <typename F> CTimedSeen fg_TimedSeen(F &&_f) { CTimedSeen T; _f(); return T; }
template <typename F> CPlain fg_TimedPlain(F &&_f) { CPlain T; _f(); return T; }
template <typename F> CTimed fg_TimedIP(DMibRunsGivenFunctionInPlace F &&_f) { CTimed T; _f(); return T; }
template <typename F> CTimed fg_TimedMaybe(F &&_f) { CTimed T; if (B()) _f(); return T; }

void fg_1() { int *p = nullptr; auto G = fg_Timed([&] { p = &t_V; }); g_p = p; } // wrong: fg_Timed direct stored after it ran
// CHECK: :[[@LINE-1]]:77: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_2() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_Timed(Z); g_p = p; } // wrong: fg_Timed direct named, stored after it ran
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_3() { int *p = &t_V; g_p = p; auto G = fg_Timed([&] { p = &g_V; }); } // wrong: fg_Timed direct stored before it is replaced
// CHECK: :[[@LINE-1]]:36: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_4() { int *p = nullptr; g_p = p; auto G = fg_Timed([&] { p = &t_V; }); } // right: fg_Timed direct stored before it runs
void fg_5() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_Timed([&] { X(); }); g_p = p; } // wrong: fg_Timed one way stored after it ran
// CHECK: :[[@LINE-1]]:100: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_6() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto Z = [&] { X(); }; auto G = fg_Timed(Z); g_p = p; } // wrong: fg_Timed one way named, stored after it ran
// CHECK: :[[@LINE-1]]:112: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_7() { int *p = &t_V; auto X = [&] { p = &g_V; }; g_p = p; auto G = fg_Timed([&] { X(); }); } // wrong: fg_Timed one way stored before it is replaced
// CHECK: :[[@LINE-1]]:64: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_8() { int *p = nullptr; auto X = [&] { p = &t_V; }; g_p = p; auto G = fg_Timed([&] { X(); }); } // right: fg_Timed one way stored before it runs
void fg_9() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_Timed([&] { A1(); }); g_p = p; } // wrong: fg_Timed one way deep stored after it ran
// CHECK: :[[@LINE-1]]:125: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_10() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); }; auto G = fg_Timed(Z); g_p = p; } // wrong: fg_Timed one way deep named, stored after it ran
// CHECK: :[[@LINE-1]]:138: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_11() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_Timed([&] { A1(); }); } // wrong: fg_Timed one way deep stored before it is replaced
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_12() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_Timed([&] { A1(); }); } // right: fg_Timed one way deep stored before it runs
void fg_13() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_Timed([&] { A1(); X(); }); g_p = p; } // wrong: fg_Timed two ways stored after it ran
// CHECK: :[[@LINE-1]]:131: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_14() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); X(); }; auto G = fg_Timed(Z); g_p = p; } // wrong: fg_Timed two ways named, stored after it ran
// CHECK: :[[@LINE-1]]:143: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_15() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_Timed([&] { A1(); X(); }); } // wrong: fg_Timed two ways stored before it is replaced
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_16() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_Timed([&] { A1(); X(); }); } // right: fg_Timed two ways stored before it runs
void fg_17() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_Timed([&] { A1(); A2(); }); g_p = p; } // wrong: fg_Timed diamond stored after it ran
// CHECK: :[[@LINE-1]]:156: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_18() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_Timed(Z); g_p = p; } // wrong: fg_Timed diamond named, stored after it ran
// CHECK: :[[@LINE-1]]:168: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_19() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_Timed([&] { A1(); A2(); }); } // wrong: fg_Timed diamond stored before it is replaced
// CHECK: :[[@LINE-1]]:113: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_20() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_Timed([&] { A1(); A2(); }); } // right: fg_Timed diamond stored before it runs
void fg_21() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto G = fg_Timed([&] { A1(); A2(); A3(); }); g_p = p; } // wrong: fg_Timed three ways stored after it ran
// CHECK: :[[@LINE-1]]:187: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_22() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto Z = [&] { A1(); A2(); A3(); }; auto G = fg_Timed(Z); g_p = p; } // wrong: fg_Timed three ways named, stored after it ran
// CHECK: :[[@LINE-1]]:199: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_23() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_Timed([&] { A1(); A2(); A3(); }); } // wrong: fg_Timed three ways stored before it is replaced
// CHECK: :[[@LINE-1]]:138: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_24() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_Timed([&] { A1(); A2(); A3(); }); } // right: fg_Timed three ways stored before it runs
void fg_25() { int *p = nullptr; auto G = fg_TimedSeen([&] { p = &t_V; }); g_p = p; } // wrong: fg_TimedSeen direct stored after it ran
// CHECK: :[[@LINE-1]]:82: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_26() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_TimedSeen(Z); g_p = p; } // wrong: fg_TimedSeen direct named, stored after it ran
// CHECK: :[[@LINE-1]]:94: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_27() { int *p = &t_V; g_p = p; auto G = fg_TimedSeen([&] { p = &g_V; }); } // wrong: fg_TimedSeen direct stored before it is replaced
// CHECK: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_28() { int *p = nullptr; g_p = p; auto G = fg_TimedSeen([&] { p = &t_V; }); } // right: fg_TimedSeen direct stored before it runs
void fg_29() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_TimedSeen([&] { X(); }); g_p = p; } // wrong: fg_TimedSeen one way stored after it ran
// CHECK: :[[@LINE-1]]:105: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_30() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto Z = [&] { X(); }; auto G = fg_TimedSeen(Z); g_p = p; } // wrong: fg_TimedSeen one way named, stored after it ran
// CHECK: :[[@LINE-1]]:117: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_31() { int *p = &t_V; auto X = [&] { p = &g_V; }; g_p = p; auto G = fg_TimedSeen([&] { X(); }); } // wrong: fg_TimedSeen one way stored before it is replaced
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_32() { int *p = nullptr; auto X = [&] { p = &t_V; }; g_p = p; auto G = fg_TimedSeen([&] { X(); }); } // right: fg_TimedSeen one way stored before it runs
void fg_33() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_TimedSeen([&] { A1(); }); g_p = p; } // wrong: fg_TimedSeen one way deep stored after it ran
// CHECK: :[[@LINE-1]]:130: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_34() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); }; auto G = fg_TimedSeen(Z); g_p = p; } // wrong: fg_TimedSeen one way deep named, stored after it ran
// CHECK: :[[@LINE-1]]:142: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_35() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedSeen([&] { A1(); }); } // wrong: fg_TimedSeen one way deep stored before it is replaced
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_36() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedSeen([&] { A1(); }); } // right: fg_TimedSeen one way deep stored before it runs
void fg_37() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_TimedSeen([&] { A1(); X(); }); g_p = p; } // wrong: fg_TimedSeen two ways stored after it ran
// CHECK: :[[@LINE-1]]:135: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_38() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); X(); }; auto G = fg_TimedSeen(Z); g_p = p; } // wrong: fg_TimedSeen two ways named, stored after it ran
// CHECK: :[[@LINE-1]]:147: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_39() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedSeen([&] { A1(); X(); }); } // wrong: fg_TimedSeen two ways stored before it is replaced
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_40() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedSeen([&] { A1(); X(); }); } // right: fg_TimedSeen two ways stored before it runs
void fg_41() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_TimedSeen([&] { A1(); A2(); }); g_p = p; } // wrong: fg_TimedSeen diamond stored after it ran
// CHECK: :[[@LINE-1]]:160: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_42() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_TimedSeen(Z); g_p = p; } // wrong: fg_TimedSeen diamond named, stored after it ran
// CHECK: :[[@LINE-1]]:172: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_43() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_TimedSeen([&] { A1(); A2(); }); } // wrong: fg_TimedSeen diamond stored before it is replaced
// CHECK: :[[@LINE-1]]:113: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_44() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_TimedSeen([&] { A1(); A2(); }); } // right: fg_TimedSeen diamond stored before it runs
void fg_45() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto G = fg_TimedSeen([&] { A1(); A2(); A3(); }); g_p = p; } // wrong: fg_TimedSeen three ways stored after it ran
// CHECK: :[[@LINE-1]]:191: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_46() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto Z = [&] { A1(); A2(); A3(); }; auto G = fg_TimedSeen(Z); g_p = p; } // wrong: fg_TimedSeen three ways named, stored after it ran
// CHECK: :[[@LINE-1]]:203: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_47() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_TimedSeen([&] { A1(); A2(); A3(); }); } // wrong: fg_TimedSeen three ways stored before it is replaced
// CHECK: :[[@LINE-1]]:138: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_48() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_TimedSeen([&] { A1(); A2(); A3(); }); } // right: fg_TimedSeen three ways stored before it runs
void fg_49() { int *p = nullptr; auto G = fg_TimedPlain([&] { p = &t_V; }); g_p = p; } // wrong: fg_TimedPlain direct stored after it ran
// CHECK: :[[@LINE-1]]:83: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_50() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_TimedPlain(Z); g_p = p; } // wrong: fg_TimedPlain direct named, stored after it ran
// CHECK: :[[@LINE-1]]:95: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_51() { int *p = &t_V; g_p = p; auto G = fg_TimedPlain([&] { p = &g_V; }); } // wrong: fg_TimedPlain direct stored before it is replaced
// CHECK: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_52() { int *p = nullptr; g_p = p; auto G = fg_TimedPlain([&] { p = &t_V; }); } // right: fg_TimedPlain direct stored before it runs
void fg_53() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_TimedPlain([&] { X(); }); g_p = p; } // wrong: fg_TimedPlain one way stored after it ran
// CHECK: :[[@LINE-1]]:106: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_54() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto Z = [&] { X(); }; auto G = fg_TimedPlain(Z); g_p = p; } // wrong: fg_TimedPlain one way named, stored after it ran
// CHECK: :[[@LINE-1]]:118: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_55() { int *p = &t_V; auto X = [&] { p = &g_V; }; g_p = p; auto G = fg_TimedPlain([&] { X(); }); } // wrong: fg_TimedPlain one way stored before it is replaced
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_56() { int *p = nullptr; auto X = [&] { p = &t_V; }; g_p = p; auto G = fg_TimedPlain([&] { X(); }); } // right: fg_TimedPlain one way stored before it runs
void fg_57() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_TimedPlain([&] { A1(); }); g_p = p; } // wrong: fg_TimedPlain one way deep stored after it ran
// CHECK: :[[@LINE-1]]:131: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_58() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); }; auto G = fg_TimedPlain(Z); g_p = p; } // wrong: fg_TimedPlain one way deep named, stored after it ran
// CHECK: :[[@LINE-1]]:143: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_59() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedPlain([&] { A1(); }); } // wrong: fg_TimedPlain one way deep stored before it is replaced
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_60() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedPlain([&] { A1(); }); } // right: fg_TimedPlain one way deep stored before it runs
void fg_61() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_TimedPlain([&] { A1(); X(); }); g_p = p; } // wrong: fg_TimedPlain two ways stored after it ran
// CHECK: :[[@LINE-1]]:136: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_62() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); X(); }; auto G = fg_TimedPlain(Z); g_p = p; } // wrong: fg_TimedPlain two ways named, stored after it ran
// CHECK: :[[@LINE-1]]:148: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_63() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedPlain([&] { A1(); X(); }); } // wrong: fg_TimedPlain two ways stored before it is replaced
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_64() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedPlain([&] { A1(); X(); }); } // right: fg_TimedPlain two ways stored before it runs
void fg_65() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_TimedPlain([&] { A1(); A2(); }); g_p = p; } // wrong: fg_TimedPlain diamond stored after it ran
// CHECK: :[[@LINE-1]]:161: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_66() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_TimedPlain(Z); g_p = p; } // wrong: fg_TimedPlain diamond named, stored after it ran
// CHECK: :[[@LINE-1]]:173: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_67() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_TimedPlain([&] { A1(); A2(); }); } // wrong: fg_TimedPlain diamond stored before it is replaced
// CHECK: :[[@LINE-1]]:113: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_68() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_TimedPlain([&] { A1(); A2(); }); } // right: fg_TimedPlain diamond stored before it runs
void fg_69() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto G = fg_TimedPlain([&] { A1(); A2(); A3(); }); g_p = p; } // wrong: fg_TimedPlain three ways stored after it ran
// CHECK: :[[@LINE-1]]:192: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_70() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto Z = [&] { A1(); A2(); A3(); }; auto G = fg_TimedPlain(Z); g_p = p; } // wrong: fg_TimedPlain three ways named, stored after it ran
// CHECK: :[[@LINE-1]]:204: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_71() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_TimedPlain([&] { A1(); A2(); A3(); }); } // wrong: fg_TimedPlain three ways stored before it is replaced
// CHECK: :[[@LINE-1]]:138: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_72() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_TimedPlain([&] { A1(); A2(); A3(); }); } // right: fg_TimedPlain three ways stored before it runs
void fg_73() { int *p = nullptr; auto G = fg_TimedIP([&] { p = &t_V; }); g_p = p; } // wrong: fg_TimedIP direct stored after it ran
// CHECK: :[[@LINE-1]]:80: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_74() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_TimedIP(Z); g_p = p; } // wrong: fg_TimedIP direct named, stored after it ran
// CHECK: :[[@LINE-1]]:92: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_75() { int *p = &t_V; g_p = p; auto G = fg_TimedIP([&] { p = &g_V; }); } // wrong: fg_TimedIP direct stored before it is replaced
// CHECK: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_76() { int *p = nullptr; g_p = p; auto G = fg_TimedIP([&] { p = &t_V; }); } // right: fg_TimedIP direct stored before it runs
void fg_77() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_TimedIP([&] { X(); }); g_p = p; } // wrong: fg_TimedIP one way stored after it ran
// CHECK: :[[@LINE-1]]:103: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_78() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto Z = [&] { X(); }; auto G = fg_TimedIP(Z); g_p = p; } // wrong: fg_TimedIP one way named, stored after it ran
// CHECK: :[[@LINE-1]]:115: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_79() { int *p = &t_V; auto X = [&] { p = &g_V; }; g_p = p; auto G = fg_TimedIP([&] { X(); }); } // wrong: fg_TimedIP one way stored before it is replaced
// CHECK: :[[@LINE-1]]:65: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_80() { int *p = nullptr; auto X = [&] { p = &t_V; }; g_p = p; auto G = fg_TimedIP([&] { X(); }); } // right: fg_TimedIP one way stored before it runs
void fg_81() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_TimedIP([&] { A1(); }); g_p = p; } // wrong: fg_TimedIP one way deep stored after it ran
// CHECK: :[[@LINE-1]]:128: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_82() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); }; auto G = fg_TimedIP(Z); g_p = p; } // wrong: fg_TimedIP one way deep named, stored after it ran
// CHECK: :[[@LINE-1]]:140: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_83() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedIP([&] { A1(); }); } // wrong: fg_TimedIP one way deep stored before it is replaced
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_84() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedIP([&] { A1(); }); } // right: fg_TimedIP one way deep stored before it runs
void fg_85() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_TimedIP([&] { A1(); X(); }); g_p = p; } // wrong: fg_TimedIP two ways stored after it ran
// CHECK: :[[@LINE-1]]:133: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_86() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); X(); }; auto G = fg_TimedIP(Z); g_p = p; } // wrong: fg_TimedIP two ways named, stored after it ran
// CHECK: :[[@LINE-1]]:145: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_87() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedIP([&] { A1(); X(); }); } // wrong: fg_TimedIP two ways stored before it is replaced
// CHECK: :[[@LINE-1]]:89: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_88() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedIP([&] { A1(); X(); }); } // right: fg_TimedIP two ways stored before it runs
void fg_89() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_TimedIP([&] { A1(); A2(); }); g_p = p; } // wrong: fg_TimedIP diamond stored after it ran
// CHECK: :[[@LINE-1]]:158: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_90() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_TimedIP(Z); g_p = p; } // wrong: fg_TimedIP diamond named, stored after it ran
// CHECK: :[[@LINE-1]]:170: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_91() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_TimedIP([&] { A1(); A2(); }); } // wrong: fg_TimedIP diamond stored before it is replaced
// CHECK: :[[@LINE-1]]:113: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_92() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_TimedIP([&] { A1(); A2(); }); } // right: fg_TimedIP diamond stored before it runs
void fg_93() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto G = fg_TimedIP([&] { A1(); A2(); A3(); }); g_p = p; } // wrong: fg_TimedIP three ways stored after it ran
// CHECK: :[[@LINE-1]]:189: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_94() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto Z = [&] { A1(); A2(); A3(); }; auto G = fg_TimedIP(Z); g_p = p; } // wrong: fg_TimedIP three ways named, stored after it ran
// CHECK: :[[@LINE-1]]:201: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_95() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_TimedIP([&] { A1(); A2(); A3(); }); } // wrong: fg_TimedIP three ways stored before it is replaced
// CHECK: :[[@LINE-1]]:138: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_96() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_TimedIP([&] { A1(); A2(); A3(); }); } // right: fg_TimedIP three ways stored before it runs
void fg_97() { int *p = nullptr; auto G = fg_TimedMaybe([&] { p = &t_V; }); g_p = p; } // wrong: fg_TimedMaybe direct stored after it ran
// CHECK: :[[@LINE-1]]:83: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_98() { int *p = nullptr; auto Z = [&] { p = &t_V; }; auto G = fg_TimedMaybe(Z); g_p = p; } // wrong: fg_TimedMaybe direct named, stored after it ran
// CHECK: :[[@LINE-1]]:95: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_99() { int *p = &t_V; g_p = p; auto G = fg_TimedMaybe([&] { p = &g_V; }); } // wrong: fg_TimedMaybe direct stored before it is replaced
// CHECK: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_100() { int *p = nullptr; g_p = p; auto G = fg_TimedMaybe([&] { p = &t_V; }); } // right: fg_TimedMaybe direct stored before it runs
void fg_101() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto G = fg_TimedMaybe([&] { X(); }); g_p = p; } // wrong: fg_TimedMaybe one way stored after it ran
// CHECK: :[[@LINE-1]]:107: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_102() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto Z = [&] { X(); }; auto G = fg_TimedMaybe(Z); g_p = p; } // wrong: fg_TimedMaybe one way named, stored after it ran
// CHECK: :[[@LINE-1]]:119: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_103() { int *p = &t_V; auto X = [&] { p = &g_V; }; g_p = p; auto G = fg_TimedMaybe([&] { X(); }); } // wrong: fg_TimedMaybe one way stored before it is replaced
// CHECK: :[[@LINE-1]]:66: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_104() { int *p = nullptr; auto X = [&] { p = &t_V; }; g_p = p; auto G = fg_TimedMaybe([&] { X(); }); } // right: fg_TimedMaybe one way stored before it runs
void fg_105() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_TimedMaybe([&] { A1(); }); g_p = p; } // wrong: fg_TimedMaybe one way deep stored after it ran
// CHECK: :[[@LINE-1]]:132: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_106() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); }; auto G = fg_TimedMaybe(Z); g_p = p; } // wrong: fg_TimedMaybe one way deep named, stored after it ran
// CHECK: :[[@LINE-1]]:144: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_107() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedMaybe([&] { A1(); }); } // wrong: fg_TimedMaybe one way deep stored before it is replaced
// CHECK: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_108() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedMaybe([&] { A1(); }); } // right: fg_TimedMaybe one way deep stored before it runs
void fg_109() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto G = fg_TimedMaybe([&] { A1(); X(); }); g_p = p; } // wrong: fg_TimedMaybe two ways stored after it ran
// CHECK: :[[@LINE-1]]:137: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_110() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto Z = [&] { A1(); X(); }; auto G = fg_TimedMaybe(Z); g_p = p; } // wrong: fg_TimedMaybe two ways named, stored after it ran
// CHECK: :[[@LINE-1]]:149: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_111() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedMaybe([&] { A1(); X(); }); } // wrong: fg_TimedMaybe two ways stored before it is replaced
// CHECK: :[[@LINE-1]]:90: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_112() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; g_p = p; auto G = fg_TimedMaybe([&] { A1(); X(); }); } // right: fg_TimedMaybe two ways stored before it runs
void fg_113() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto G = fg_TimedMaybe([&] { A1(); A2(); }); g_p = p; } // wrong: fg_TimedMaybe diamond stored after it ran
// CHECK: :[[@LINE-1]]:162: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_114() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto Z = [&] { A1(); A2(); }; auto G = fg_TimedMaybe(Z); g_p = p; } // wrong: fg_TimedMaybe diamond named, stored after it ran
// CHECK: :[[@LINE-1]]:174: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_115() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_TimedMaybe([&] { A1(); A2(); }); } // wrong: fg_TimedMaybe diamond stored before it is replaced
// CHECK: :[[@LINE-1]]:114: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_116() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; g_p = p; auto G = fg_TimedMaybe([&] { A1(); A2(); }); } // right: fg_TimedMaybe diamond stored before it runs
void fg_117() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto G = fg_TimedMaybe([&] { A1(); A2(); A3(); }); g_p = p; } // wrong: fg_TimedMaybe three ways stored after it ran
// CHECK: :[[@LINE-1]]:193: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_118() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; auto Z = [&] { A1(); A2(); A3(); }; auto G = fg_TimedMaybe(Z); g_p = p; } // wrong: fg_TimedMaybe three ways named, stored after it ran
// CHECK: :[[@LINE-1]]:205: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_119() { int *p = &t_V; auto X = [&] { p = &g_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_TimedMaybe([&] { A1(); A2(); A3(); }); } // wrong: fg_TimedMaybe three ways stored before it is replaced
// CHECK: :[[@LINE-1]]:139: warning: a pointer to thread-local data is stored in the variable 'g_p'
void fg_120() { int *p = nullptr; auto X = [&] { p = &t_V; }; auto A1 = [&] { X(); }; auto A2 = [&] { X(); }; auto A3 = [&] { A1(); }; g_p = p; auto G = fg_TimedMaybe([&] { A1(); A2(); A3(); }); } // right: fg_TimedMaybe three ways stored before it runs
