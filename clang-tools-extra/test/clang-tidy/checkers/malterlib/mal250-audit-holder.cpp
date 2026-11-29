// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Audit of the differential, A7 amended: the holder REPORT, beside the
// fixed-path credit. A DMibSetInConstructor member is changed where what
// holds it is replaced (the target of an implicit or defaulted copy or
// move assignment) or moved from (the source of an implicit or defaulted
// move construction or move assignment), outside a constructor or
// destructor of the member's class. A user-written operation is judged in
// its own body, a copy's source isn't changed, the function's own object
// isn't reported (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CState
{
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct CWritten
{
	CWritten &operator = (CWritten const &_Other) { return *this; }
	DMibSetInConstructor NMib::NContainer::TCVector<int> m_Values;
};
struct CApp : CActor
{
	void f_Replaced(CState const &_Other) { mp_State = _Other; } // W (not reported by f9e5b751093e): replaced by the defaulted copy assignment
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_MovedFrom() { CState Taken(fg_Move(mp_State)); (void)Taken; } // W (not reported by f9e5b751093e): moved from by the defaulted move constructor
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_CopySource(CState &_Other) { _Other = mp_State; } // W (not reported by f9e5b751093e): the parameter's object replaced; mp_State, the copy's source, isn't changed
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Values' is declared to change only while its object is made (DMibSetInConstructor), but{{.*}}
	void f_CopySourceOnly() { CState Copy(mp_State); (void)Copy; } // C: a copy's source isn't changed
	void f_Local(CState const &_Other) { CState Local; Local = _Other; CState Moved(fg_Move(Local)); (void)Moved; } // C: the function's own object
	void f_UserWritten(CWritten const &_Other) { mp_Written = _Other; } // C: a user-written assignment, judged in its own body
	CState mp_State;
	CWritten mp_Written;
};
