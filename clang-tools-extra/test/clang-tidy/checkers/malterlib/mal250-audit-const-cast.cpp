// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Audit of the differential, regressions A and B: the credit treats a const
// member as never changing, so a write to it through a cast that takes its
// const away is reported, as before this work; a cast only read, or of a
// mutable member, isn't (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
void fg_Read(int const *_pValue);
struct CBox
{
	mutable int m_Cache = 0;
};
struct CApp : CActor
{
	void f_CastAway() { const_cast<NMib::NContainer::TCVector<int> &>(mp_Const).f_Clear(); } // C (not reported by f9e5b751093e): a non-const call through the cast
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Const' is const, which coroutines rely on to keep what they look up in it across suspe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:22: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_CastAwayAddress() { *const_cast<int *>(&mp_ConstArray[0]) = 1; } // W (not reported by f9e5b751093e): written through the cast of its address
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_ConstArray' is const, which coroutines rely on to keep what they look up in it across {{.*}}
	void f_FunctionalCast() { using CRef = int &; (CRef(mp_ConstValue)) = 2; } // W (not reported by f9e5b751093e): a functional cast that removes const
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_ConstValue' is const, which coroutines rely on to keep what they look up in it across {{.*}}
	int f_ReadThroughCast() { auto pValue = const_cast<int *>(&mp_ConstValue); fg_Read(pValue); return *pValue; } // C: the cast only read
	void f_Mutable() { const_cast<int &>(mp_Box.m_Cache) = 1; } // C: a mutable member isn't part of it
	NMib::NContainer::TCVector<int> const mp_Const;
	int const mp_ConstArray[2] = {1, 2};
	int const mp_ConstValue = 0;
	CBox const mp_Box;
};
