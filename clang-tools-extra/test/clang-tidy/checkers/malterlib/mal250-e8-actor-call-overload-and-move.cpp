// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs -isystem %S/Inputs/mal250-system

// DEFINITION-2 4.2.1: an actor call is a call of the member function it names, each argument judged as given to its
// parameter: also where a cast selects the overload (no other spelling names one), and where an argument is a recognised
// move of what is proven. Marks: // W wrong, // C correct.
#include "malterlib-concurrency.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
typedef char const *TV;
inline constexpr char gc_C = 'x';
bool fg_B();
struct CBase : CActor { TCFuture<int> f_Inherited(DMibStaticStorage TV _p); TCFuture<int> f_Inherited(int _i); };
struct CApp : CBase
{
	TCFuture<int> f_Do(DMibStaticStorage TV _p);
	TCFuture<int> f_Over(DMibStaticStorage TV _p);
	TCFuture<int> f_Over(int _i);
	TCFuture<int> f_Quiet(DMibStaticStorage TV _p) noexcept;
	TCFuture<int> f_Quiet(int _i);
	TCFuture<int> f_Changes(TV &_p);
};
using FTake = TCFuture<int> (CApp::*)(TV);
void fg_Keep(FTake _f);

// The overload named by a cast.
TCFuture<int> o01(TCActor<CApp> _A) { co_await _A(static_cast<TCFuture<int> (CApp::*)(TV)>(&CApp::f_Over), &gc_C); co_return 0; } // C
TCFuture<int> o02(TCActor<CApp> _A) { co_await _A(static_cast<TCFuture<int> (CApp::*)(DMibStaticStorage TV _p)>(&CApp::f_Over), &gc_C); co_return 0; } // C
TCFuture<int> o03(TCActor<CApp> _A) { co_await _A((FTake)&CApp::f_Over, "x"); co_return 0; } // C
TCFuture<int> o04(TCActor<CApp> _A) { co_await _A(static_cast<TCFuture<int> (CApp::*)(int)>(&CApp::f_Over), 1); co_return 0; } // C
TCFuture<int> o05(TCActor<CApp> _A) { co_await _A(static_cast<FTake>(&CApp::f_Quiet), &gc_C); co_return 0; } // C
TCFuture<int> o06(TCActor<CApp> _A) { co_await _A(static_cast<FTake>(&CApp::f_Inherited), &gc_C); co_return 0; } // C
TCFuture<int> o07(TCActor<CApp> _A) { co_await _A.f_Bind<static_cast<FTake>(&CApp::f_Over)>(&gc_C); co_return 0; } // C
TCFuture<int> v01(TCActor<CApp> _A, TV _p) { co_await _A(static_cast<TCFuture<int> (CApp::*)(TV)>(&CApp::f_Over), _p); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> v02(TCActor<CApp> _A, TV _p) { co_await _A(static_cast<TCFuture<int> (CApp::*)(DMibStaticStorage TV _p)>(&CApp::f_Over), _p); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> v03(TCActor<CApp> _A, TV _p) { co_await _A((FTake)&CApp::f_Over, _p); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> v05(TCActor<CApp> _A, TV _p) { co_await _A(static_cast<FTake>(&CApp::f_Quiet), _p); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> v06(TCActor<CApp> _A, TV _p) { co_await _A(static_cast<FTake>(&CApp::f_Inherited), _p); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> v07(TCActor<CApp> _A, TV _p) { co_await _A.f_Bind<static_cast<FTake>(&CApp::f_Over)>(_p); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
// Anywhere else the cast makes a pointer that lost the declaration, and a cast to another type selects nothing.
void v08() { fg_Keep(static_cast<FTake>(&CApp::f_Over)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a pointer to 'f_Over', which has a parameter declared to point to what has static sto{{.*}}
void v09() { FTake f = static_cast<FTake>(&CApp::f_Over); fg_Keep(f); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to 'f_Over', which has a parameter declared to point to what has static sto{{.*}}
TCFuture<int> v10(TCActor<CApp> _A) { co_await _A(reinterpret_cast<TCFuture<int> (CApp::*)(char *)>(static_cast<FTake>(&CApp::f_Over)), nullptr); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:121: warning: a pointer to 'f_Over', which has a parameter declared to point to what has static sto{{.*}}

// A moved argument.
TCFuture<int> m01(TCActor<CApp> _A) { TV v = &gc_C; co_await _A(&CApp::f_Do, fg_Move(v)); co_return 0; } // C
TCFuture<int> m02(TCActor<CApp> _A) { TV v = nullptr; if (fg_B()) v = "x"; co_await _A(&CApp::f_Do, fg_Move(v)); co_return 0; } // C
TCFuture<int> m03(TCActor<CApp> _A, DMibStaticStorage TV _p) { co_await _A(&CApp::f_Do, fg_Move(_p)); co_return 0; } // C
TCFuture<int> m04(TCActor<CApp> _A, TV _p) { TV v = _p; co_await _A(&CApp::f_Do, fg_Move(v)); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> m05(TCActor<CApp> _A, TV _p) { TV v = &gc_C; v = _p; co_await _A(&CApp::f_Do, fg_Move(v)); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> m06(TCActor<CApp> _A, TV _p) { co_await _A(&CApp::f_Do, fg_Move(_p)); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
TCFuture<int> m07(TCActor<CApp> _A) { TV v = &gc_C; co_await _A(&CApp::f_Changes, v); co_await _A(&CApp::f_Do, fg_Move(v)); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
