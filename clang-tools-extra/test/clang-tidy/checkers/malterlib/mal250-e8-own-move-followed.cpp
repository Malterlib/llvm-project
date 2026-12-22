// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference,malterlib-coroutine-reference-parameter,malterlib-coroutine-unsafe-this,malterlib-continue-running-on-actor %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// A project's own move, a free function or a static member that nobody declared or listed: where a value is followed to a report
// it may give back what it is given, by its type; where the answer is trusted (a switch back to the own actor), it doesn't count.
// Marks: // W wrong, // C correct.
#include "malterlib-concurrency.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
namespace NFree { template <typename T> struct TCBare { using C = T; }; template <typename T> struct TCBare<T &> { using C = T; }; template <typename T> typename TCBare<T>::C &&fg_Move(T &&_t) noexcept; template <typename T> T &&fg_Forward(typename TCBare<T>::C &_t) noexcept; }
struct CStatic { template <typename T> struct TCBare { using C = T; }; template <typename T> struct TCBare<T &> { using C = T; }; template <typename T> static typename TCBare<T>::C &&fg_Move(T &&_t) noexcept; template <typename T> static T &&fg_Forward(typename TCBare<T>::C &_t) noexcept; };
TCFuture<int> fg_Work(); TCFuture<int> fg_Read(int const &_Value, int _Other); TCFuture<int> fg_Next();
struct CTextStrSpan { char const *m_pStr; unsigned m_Length; };
struct CApp : CActor
{
	NMib::NContainer::TCMap<int, int> mp_Values; int mp_n = 0; TCActor<CApp> mp_Other;
	TCFuture<int *> fp_Find() { co_return mp_Values.f_FindEqual(1); }
	TCFuture<int> w01() { auto P = fp_Find(); int *p = co_await NFree::fg_Move(P); co_await fg_Work(); co_return *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w02() { auto T = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(mp_Other); auto S = fg_ContinueRunningOnActor(T); co_await NFree::fg_Move(S); co_return mp_n; } // W not told to be back
// CHECK-MESSAGES: :[[@LINE-1]]:176: warning: the object of the actor is used after 'fg_ContinueRunningOnActor' moved the coroutine{{.*}}
	TCFuture<int> w03() { auto T = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(mp_Other); auto S = fg_ContinueRunningOnActor(T); auto M = NFree::fg_Move(S); co_await fg_Move(M); co_return mp_n; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:197: warning: the object of the actor is used after 'fg_ContinueRunningOnActor' moved the coroutine{{.*}}
	TCFuture<int> c01() { auto T = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(mp_Other); auto S = fg_ContinueRunningOnActor(T); auto M = fg_Move(S); co_await fg_Move(M); co_return mp_n; } // C back
};
struct CState { int m_Value = 1; TCFuture<int> w04() { auto *pThis = this; return fg_CallSafe([pMoved = NFree::fg_Move(pThis)]() -> TCFuture<int> { co_await fg_Work(); co_return pMoved->m_Value; }); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: a TCFuture coroutine lambda captures 'pMoved', which points to or into the object of {{.*}}
TCFuture<CTextStrSpan> w05(char const *_pText) { CTextStrSpan First{_pText, 1}; CTextStrSpan Result = NFree::fg_Move(First); co_return Result; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: TCFuture coroutine 'w05' uses '_pText' after a suspension, but it takes it as 'const {{.*}}
TCFuture<int> w06(int &_Value) { co_return co_await fg_Read(NFree::fg_Move(_Value), co_await fg_Next()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'w06' uses '_Value' after a suspension, but it takes it as 'int &'{{.*}}

struct CApp2 : CActor
{
	NMib::NContainer::TCMap<int, int> mp_Values; int mp_n = 0; TCActor<CApp2> mp_Other;
	TCFuture<int *> fp_Find() { co_return mp_Values.f_FindEqual(1); }
	TCFuture<int> w11() { auto P = fp_Find(); int *p = co_await CStatic::fg_Move(P); co_await fg_Work(); co_return *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'p' refers into the data of the actor and is used after a suspension, during which ot{{.*}}
	TCFuture<int> w12() { auto T = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(mp_Other); auto S = fg_ContinueRunningOnActor(T); co_await CStatic::fg_Move(S); co_return mp_n; } // W not told to be back
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: the object of the actor is used after 'fg_ContinueRunningOnActor' moved the coroutine{{.*}}
	TCFuture<int> w13() { auto T = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(mp_Other); auto S = fg_ContinueRunningOnActor(T); auto M = CStatic::fg_Move(S); co_await fg_Move(M); co_return mp_n; } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:199: warning: the object of the actor is used after 'fg_ContinueRunningOnActor' moved the coroutine{{.*}}
	TCFuture<int> c11() { auto T = fg_ThisActor(this); co_await fg_ContinueRunningOnActor(mp_Other); auto S = fg_ContinueRunningOnActor(T); auto M = fg_Move(S); co_await fg_Move(M); co_return mp_n; } // C back
};
struct CState2 { int m_Value = 1; TCFuture<int> w14() { auto *pThis = this; return fg_CallSafe([pMoved = CStatic::fg_Move(pThis)]() -> TCFuture<int> { co_await fg_Work(); co_return pMoved->m_Value; }); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: a TCFuture coroutine lambda captures 'pMoved', which points to or into the object of {{.*}}
TCFuture<CTextStrSpan> w15(char const *_pText) { CTextStrSpan First{_pText, 1}; CTextStrSpan Result = CStatic::fg_Move(First); co_return Result; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: TCFuture coroutine 'w15' uses '_pText' after a suspension, but it takes it as 'const {{.*}}
TCFuture<int> w16(int &_Value) { co_return co_await fg_Read(CStatic::fg_Move(_Value), co_await fg_Next()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: TCFuture coroutine 'w16' uses '_Value' after a suspension, but it takes it as 'int &'{{.*}}
