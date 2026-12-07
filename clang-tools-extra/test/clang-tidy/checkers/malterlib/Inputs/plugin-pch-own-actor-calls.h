// The precompiled header of plugin-pch-own-actor-calls.cpp: calls of functions
// the compile that includes it defines.
#pragma once
#include "malterlib-concurrency.h"
namespace NOwnCalls
{
	using namespace NMib::NStorage;
	TCFuture<int> fg_Work();
	struct CApp : public NMib::NConcurrency::CActor
	{
		TCFuture<int> f_Read();
		TCFuture<int> f_ReadHeader();
		int m_Value = 0;
		CApp *m_pOther = nullptr;
	};
	// Defined in the compile; given another actor here.
	TCFuture<int> fg_ReadApp(CApp *_pThis);
	inline TCFuture<int> fg_ReadOther(CApp *_pApp) { return fg_ReadApp(_pApp->m_pOther); }
	// Defined in the compile; its only call, given the actor it runs on, is
	// here.
	TCFuture<int> fg_ReadOnlyHeaderCall(CApp *_pThis);
	inline TCFuture<int> CApp::f_ReadHeader() { return fg_ReadOnlyHeaderCall(this); }
}
