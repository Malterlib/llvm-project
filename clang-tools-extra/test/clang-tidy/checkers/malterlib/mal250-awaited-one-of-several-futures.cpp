// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A function that gives back one of several futures awaits none of them: the other can end the wait (R63, R151 (c), R177, R195).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
using FI = TCFuture<int>; bool fg_B(); FI fg_Wait(); void fg_UseI(int);
template <typename F> requires requires (F &_g) { _g(); } FI fg_BeforeFuture(DMibRunsGivenFunctionBeforeCompletion F &&_f) { _f(); return fg_Wait(); }
#define BF fg_BeforeFuture([&] { fg_UseI(_p); })
FI &&fg_Wrap(DMibReturnsPart() FI &&_a); FI &&fg_Either(DMibReturnsPart() FI &&_a, FI &&_b);
template <typename T> FI &&fg_With(DMibReturnsPart() FI &&_a, T _b);
struct CCtx; struct CPlx { virtual ~CPlx(); int m_n; }; struct CPlf final { virtual ~CPlf(); int m_n; };
struct CFree { int m_n; }; 
struct CMyAwaiter { bool await_ready(); void await_suspend(std::coroutine_handle<>); void await_resume(); }; CMyAwaiter operator co_await (CFree _f);
template <typename T> struct TFree { T m_v; }; template <typename T> CMyAwaiter operator co_await (TFree<T> const &_f);
struct CFriend { int m_n; friend CMyAwaiter operator co_await (CFriend const &) { return {}; } };
struct CTempl { template <typename T> CMyAwaiter f_No(); template <typename T = int> CMyAwaiter operator co_await (); };
template <typename T> struct TSk { T m_v; FI m_F; }; template <typename T> struct TSn { T m_v; }; struct CSk { TSk<int> *m_p; }; struct CSn { TSn<int> *m_p; };
template <typename T> struct TSp { T m_v; }; template <typename T> struct TSp<T *> { FI m_F; }; struct CSp { TSp<int> *m_p; };
template <typename T> struct TOut { struct CIn { T m_t; int m_n; }; struct CFu { FI m_F; }; }; struct CIn { TOut<int>::CIn *m_p; }; struct CFu { TOut<int>::CFu *m_p; }; struct CInF { TOut<FI>::CIn *m_p; };
template <typename T> struct TGrow { TGrow<T *> *m_p; T m_v; }; struct CGrow { TGrow<int> *m_p; };
template <typename T> struct TDep { typename T::CX m_x; }; struct CX1 { struct CX { }; }; struct CDep { TDep<CX1> *m_p; };
struct CAct { FI &&f_Pass(DMibReturnsPart() FI &&_a); int m_n; FI m_F; virtual ~CAct(); FI fo_Go() { int _p = 0; co_await f_Pass(BF); co_return 0; } }; // C on this
struct CPlainO { FI &&f_Pass(DMibReturnsPart() FI &&_a); int m_n; }; struct CHasF { FI &&f_Pass(DMibReturnsPart() FI &&_a); FI m_F; };
FI f01() { int _p = 0; co_await fg_Wrap(BF); co_return 0; } // C
FI f02() { int _p = 0; co_await fg_Either(BF, fg_Wait()); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f03(void *(&_a)[2]) { int _p = 0; co_await fg_With<void *(&)[2]>(BF, _a); co_return 0; } // W an array of untold
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f04(CCtx *(&_a)[2]) { int _p = 0; co_await fg_With<CCtx *(&)[2]>(BF, _a); co_return 0; } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f05(CPlx *(&_a)[2]) { int _p = 0; co_await fg_With<CPlx *(&)[2]>(BF, _a); co_return 0; } // W polymorphic
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f06(_Atomic(FI *) &_a) { int _p = 0; co_await fg_With<_Atomic(FI *) &>(BF, _a); co_return 0; } // W atomic
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f07(_Atomic(int *) &_a) { int _p = 0; co_await fg_With<_Atomic(int *) &>(BF, _a); co_return 0; } // C atomic number
FI f08() { int _p = 0; co_await fg_With<CFree>(BF, CFree{}); co_return 0; } // W free operator
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f09() { int _p = 0; co_await fg_With<TFree<int>>(BF, TFree<int>{}); co_return 0; } // W free operator template
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f10() { int _p = 0; co_await fg_With<CFriend>(BF, CFriend{}); co_return 0; } // W friend
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f11() { int _p = 0; co_await fg_With<CTempl>(BF, CTempl{}); co_return 0; } // W member template
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f12(CSk const &_a) { int _p = 0; co_await fg_With<CSk const &>(BF, _a); co_return 0; } // W the template tells
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f13(CSn const &_a) { int _p = 0; co_await fg_With<CSn const &>(BF, _a); co_return 0; } // C the template tells
FI f14(CSp const &_a) { int _p = 0; co_await fg_With<CSp const &>(BF, _a); co_return 0; } // W a partial one, which isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f15(CIn const &_a) { int _p = 0; co_await fg_With<CIn const &>(BF, _a); co_return 0; } // C a member class
FI f16(CFu const &_a) { int _p = 0; co_await fg_With<CFu const &>(BF, _a); co_return 0; } // W a member class
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f17(CInF const &_a) { int _p = 0; co_await fg_With<CInF const &>(BF, _a); co_return 0; } // W by the outer argument
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f18(CGrow const &_a) { int _p = 0; co_await fg_With<CGrow const &>(BF, _a); co_return 0; } // C grows without end
FI f19(CDep const &_a) { int _p = 0; co_await fg_With<CDep const &>(BF, _a); co_return 0; } // W the pattern can't tell
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f20(CPlx &_a) { int _p = 0; co_await fg_With<CPlx &>(BF, _a); co_return 0; } // W polymorphic, by its address
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f21(CPlf &_a) { int _p = 0; co_await fg_With<CPlf &>(BF, _a); co_return 0; } // C final
FI f22(CPlx _a) { int _p = 0; co_await fg_With<CPlx>(BF, _a); co_return 0; } // C by value
FI f23(int CPlx::*_a, void (*_b)()) { int _p = 0; co_await fg_With(BF, _a); co_await fg_With(BF, _b); co_return 0; } // C no future
FI f24(CPlainO &_o) { int _p = 0; co_await _o.f_Pass(BF); co_return 0; } // C a plain object
FI f25(CHasF &_o) { int _p = 0; co_await _o.f_Pass(BF); co_return 0; } // W its object holds one
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f26(CAct &_o) { int _p = 0; co_await _o.f_Pass(BF); co_return 0; } // W another object
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: '_p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
FI f27() { int _p = 0; co_await fg_With<char const *>(BF, "a"); co_await fg_With(BF, 3); co_return 0; } // C text, a number
