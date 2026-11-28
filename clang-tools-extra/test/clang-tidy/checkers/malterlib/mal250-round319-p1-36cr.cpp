// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-36cr (lines marked // W must warn, // C must stay clean).
#include "mal250-round319-stable.h"
struct CInner
{
	DMibSetInConstructor TCVector<int> m_Values;
};
struct COuter
{
	mutable CInner m_Inner;
};
struct CPlainOuter
{
	CInner m_Inner;
};
struct CA : CActor
{
	TCFuture<int> f_Mutable()
	{
		auto p = mp_Outer.m_Inner.m_Values.data();
		co_await fg_Suspend();
		co_return *p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	TCFuture<int> f_Plain()
	{
		auto p = mp_Plain.m_Inner.m_Values.data();
		co_await fg_Suspend();
		co_return *p; // W (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path) control
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a su{{.*}}
	}
	COuter mp_Outer;
	CPlainOuter mp_Plain;
};
