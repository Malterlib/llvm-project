// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 CREDIT shapes C31 and C29 of DMibStaticStorage: what an annotated member or result points to is static in a reference capture; an annotated reference parameter of an actor's member function is a misuse credited nowhere, of a free function it is credited (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_ID; };
struct COperation
{
	DMibStaticStorage CDescription const *m_pDescription;
	CDescription const *m_pOther;
};
COperation fg_ReadOperation();
DMibStaticStorage CDescription const *fg_Lookup();
CDescription const *fg_LookupPlain();
// C31: an annotated member or result loaded in a reference capture.
auto fg_Member()
{
	auto Operation = fg_ReadOperation();
	return [&Description = *Operation.m_pDescription]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // C
}
auto fg_MemberControl()
{
	auto Operation = fg_ReadOperation();
	return [&Description = *Operation.m_pOther]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: a TCFuture coroutine lambda captures 'Description' by refere{{.*}}
}
auto fg_Result()
{
	return [&Description = *fg_Lookup()]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // C
}
auto fg_ResultControl()
{
	return [&Description = *fg_LookupPlain()]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: a TCFuture coroutine lambda captures 'Description' by refere{{.*}}
}
auto fg_Parameter(DMibStaticStorage CDescription const *_pDescription)
{
	return [&Description = *_pDescription]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // C
}
// C29: an annotated reference parameter of a member function of an actor
// (a misuse, credited nowhere); of a free function, an actor referred to.
struct CApp : CActor
{
	auto f_Make(DMibStaticStorage CDescription const &_Description)
	{
		return [&Description = _Description]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by refere{{.*}}
	}
	auto f_MakePlain(CDescription const &_Description)
	{
		return [&Description = _Description]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by refere{{.*}}
	}
	int m_Value = 0;
};
auto fg_FreeActor(DMibStaticStorage CApp &_App)
{
	return [&App = _App]() -> TCFuture<int> { co_await fg_Suspend(); co_return App.m_Value; }; // C
}
