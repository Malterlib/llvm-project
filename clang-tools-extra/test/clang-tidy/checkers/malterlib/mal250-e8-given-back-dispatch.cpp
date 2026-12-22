// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter,malterlib-coroutine-reference-capture,malterlib-coroutine-unsafe-this,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// A function that isn't listed MAY give back what it is given, by its type. That is only added to what else is known of the call:
// that it gives another actor stays, as for its twin that gives nothing. Marks: // W wrong, // C correct, a line without one as it is reported.
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency; struct CAct;
TCActor<CAct> &fg_Next(TCActor<CAct> &_A); void fg_NextV(TCActor<CAct> &_A); TCActor<CAct> &&fg_Pick(TCActor<CAct> &_A); struct CT { static TCActor<CAct> &fs_Next(TCActor<CAct> &_A); };
struct CAct : CActor { int m_Value; TCActor<CAct> m_Other;
	void a01() { TCActor<CAct> A = fg_ThisActor(this); fg_NextV(A); g_Dispatch(A) / [this]() { return m_Value; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: a lambda that captures 'this' of actor 'CAct' runs on another actor, where using the {{.*}}
	void a02() { TCActor<CAct> A = fg_ThisActor(this); fg_Next(A); g_Dispatch(A) / [this]() { return m_Value; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a lambda that captures 'this' of actor 'CAct' runs on another actor, where using the {{.*}}
	void a03() { TCActor<CAct> A = fg_ThisActor(this); CT::fs_Next(A); g_Dispatch(A) / [this]() { return m_Value; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: a lambda that captures 'this' of actor 'CAct' runs on another actor, where using the {{.*}}
	void a04() { TCActor<CAct> A = fg_ThisActor(this); g_Dispatch(fg_Pick(A)) / [this]() { return m_Value; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a lambda that captures 'this' of actor 'CAct' runs on another actor, where using the {{.*}}
	void a05() { TCActor<CAct> A = fg_ThisActor(this); auto B = fg_Pick(A); g_Dispatch(B) / [this]() { return m_Value; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: a lambda that captures 'this' of actor 'CAct' runs on another actor, where using the {{.*}}
	void a06() { TCActor<CAct> A = fg_ThisActor(this); g_Dispatch(A) / [this]() { return m_Value; }; } // C
};
