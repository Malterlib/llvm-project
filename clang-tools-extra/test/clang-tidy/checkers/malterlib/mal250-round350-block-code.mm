// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Round 350, stable-members finding 2: "which function's code is this" has
// one answer: an Objective-C block's code, like a lambda's, is its own
// place, also in a constructor body and in a member initializer, so a
// pointer to a DMibSetInConstructor member applied to `this` in a block
// there is reported, as the direct write is (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-concurrency.h"
struct CApp
{
	CApp()
		: mp_fInit(^{ (this->*&CApp::m_X) = 3; }) // W in a block of a member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'CApp' is not analysed by the malterlib checks because it uses a block capturing this while the obje{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:17: warning: 'm_X' is declared to change only while its object is made (DMibSetInConstructor), but is changed her{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:26: warning: a pointer to 'm_X', a member declared DMibSetInConstructor, is taken here, through which it can be changed any{{.*}}
	{
		mp_fLater = ^{ (this->*&CApp::m_X) = 5; }; // W (not reported by bfd9062ece88): in a block of the body
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_X' is declared to change only while its object is made (DMibSetInConstructor), but is changed her{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: a pointer to 'm_X', a member declared DMibSetInConstructor, is taken here, through which it can be changed any{{.*}}
		mp_fLater2 = ^{ m_X = 6; }; // W the direct write
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_X' is declared to change only while its object is made (DMibSetInConstructor), but is changed her{{.*}}
		(this->*&CApp::m_X) = 7; // C applied right away to this where it is made
	}
	int m_X DMibSetInConstructor = 0;
	void (^mp_fInit)() = nullptr;
	void (^mp_fLater)() = nullptr;
	void (^mp_fLater2)() = nullptr;
};
