// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-35 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CCopyOnly
{
	CCopyOnly();
	CCopyOnly(CCopyOnly const &_Other);
	CCopyOnly &operator = (CCopyOnly const &_Other);
	int m_N = 0;
};
struct CHolder
{
	DMibSetInConstructor CCopyOnly m_Resource;
};
struct CMovable
{
	CMovable();
	CMovable(CMovable const &_Other);
	CMovable(CMovable &&_Other);
};
struct CHolder2
{
	DMibSetInConstructor CMovable m_Resource;
};
struct CA : CActor
{
	void f_Move()
	{
		CHolder Copy(static_cast<CHolder &&>(mp_Holder)); // W (round 321 rewrite: A7: a defaulted move of a member that is not trivially copyable)
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'm_Resource' is declared to change only while its object is {{.*}}
	}
	void f_Control()
	{
		CHolder2 Copy(static_cast<CHolder2 &&>(mp_Holder2)); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_Resource' is declared to change only while its object is {{.*}}
	}
	CHolder mp_Holder;
	CHolder2 mp_Holder2;
};
