// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 334, static-storage finding 1: the credit of an annotation at a use
// of a name resolves the name (staticStorageAt): a copy a lambda holds,
// reassigned in a mutable lambda or of a reference, isn't the annotated
// declaration (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CDescription { int m_ID; };
DMibStaticStorage CDescription const *fg_Lookup();

auto fg_MutableParam(DMibStaticStorage CDescription const *_pStatic, CDescription const *_pCaller)
{
	return [_pStatic, _pCaller]() mutable
	{
		_pStatic = _pCaller;
		return [&Description = *_pStatic]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by reference but is not called directly{{.*}}
	};
}
auto fg_MutableParamControl(CDescription const *_pStatic, CDescription const *_pCaller)
{
	return [_pStatic, _pCaller]() mutable
	{
		_pStatic = _pCaller;
		return [&Description = *_pStatic]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by reference but is not called directly{{.*}}
	};
}

auto fg_Mutable(CDescription const *_pCaller)
{
	DMibStaticStorage CDescription const *p = fg_Lookup();
	return [p, _pCaller]() mutable
	{
		p = _pCaller;
		return [&Description = *p]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by reference but is not called directly{{.*}}
	};
}
auto fg_MutableControl(CDescription const *_pCaller)
{
	CDescription const *p = fg_Lookup();
	return [p, _pCaller]() mutable
	{
		p = _pCaller;
		return [&Description = *p]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by reference but is not called directly{{.*}}
	};
}
auto fg_Direct(CDescription const *_pCaller)
{
	return [_pCaller]() mutable
	{
		return [&Description = *_pCaller]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by reference but is not called directly{{.*}}
	};
}
auto fg_ReferenceCopy(DMibStaticStorage CDescription const &_rStatic)
{
	return [_rStatic]()
	{
		return [&Description = _rStatic]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by reference but is not called directly{{.*}}
	};
}
auto fg_ReferenceCopyControl(CDescription const &_rStatic)
{
	return [_rStatic]()
	{
		return [&Description = _rStatic]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: a TCFuture coroutine lambda captures 'Description' by reference but is not called directly{{.*}}
	};
}
auto fg_Kept(DMibStaticStorage CDescription const *_pStatic)
{
	return [_pStatic]()
	{
		return [&Description = *_pStatic]() -> TCFuture<int> { co_await fg_Suspend(); co_return Description.m_ID; }; // C
	};
}
