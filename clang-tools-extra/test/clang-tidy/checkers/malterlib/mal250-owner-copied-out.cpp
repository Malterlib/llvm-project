// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The ownership of a local shared owner leaves when a copy of it goes into what leaves the function: also a copy made by a
// capture of a closure that is stored in a member or returned (`o_Ref.m_fWake = [pEvent] {...}`), and a copy a member function
// of the owner gives (`pOwner.f_ShareAsConst()`) assigned to a member. Such a copy keeps alive only what the same closure
// captures beside it (R77, mal250-owner-beside-part): a reference returned or a pointer kept elsewhere is reported, as at the
// pushed head (known false here). A copy kept only in a local closure, or a shared owner given to nothing that leaves, still
// ends with the local. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CEvent { void f_Signal(); };
NMib::NStorage::TCSharedPointer<CEvent> fg_MakeEvent();
struct CReferenceCount { NMib::NFunction::TCFunction<void ()> m_fWake; };
CEvent &fg_CreateWakeEvent(CReferenceCount &o_ReferenceCount)
{
	NMib::NStorage::TCSharedPointer<CEvent> pEvent = fg_MakeEvent();
	o_ReferenceCount.m_fWake = [pEvent] { pEvent->f_Signal(); };
	return *pEvent; // W known false (R77): the return is not kept by the closure that captures the owner
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'pEvent' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
CEvent &fg_LocalClosure()
{
	NMib::NStorage::TCSharedPointer<CEvent> pEvent = fg_MakeEvent();
	NMib::NFunction::TCFunction<void ()> fWake = [pEvent] { pEvent->f_Signal(); };
	return *pEvent; // W: the closure is local too
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'pEvent' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
CEvent &fg_ByReference(CReferenceCount &o_ReferenceCount)
{
	NMib::NStorage::TCSharedPointer<CEvent> pEvent = fg_MakeEvent();
	o_ReferenceCount.m_fWake = [&pEvent] { pEvent->f_Signal(); };
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'pEvent' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	return *pEvent; // W: captured by reference: no copy of the owner
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'pEvent' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
struct COwner { int m_Array[4]; };
struct CShared
{
	CShared()
	{
		NMib::NStorage::TCSharedPointer<COwner> pOwner = new COwner;
		mp_pData = pOwner->m_Array; // W known false (R77): the pointer is not captured by a closure that holds the copy
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pOwner' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
		mp_pOwner = pOwner.f_ShareAsConst();
	}
	CShared(int)
	{
		NMib::NStorage::TCSharedPointer<COwner> pOwner = new COwner;
		mp_pData = pOwner->m_Array; // W: the owner is not shared into anything
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'pOwner' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	}
	int const *mp_pData = nullptr;
	NMib::NStorage::TCSharedPointer<COwner const> mp_pOwner;
};

// What a local shared owner owns is held by the locals that share it: when every one of them is a local that stays (the owner
// itself, a client object made from it), it ends with the last of them, so a closure kept in it that captures a local declared
// BEFORE all of them (p52, the command-line specification) isn't kept beyond. One of the owners leaving makes it leave.
struct CSpecification
{
	void f_Register(DMibKeepsArgument NMib::NFunction::TCFunction<int ()> &&_fCommand);
};
struct CClient
{
	CClient(DMibKeepsArgument NMib::NStorage::TCSharedPointer<CSpecification> const &_pSpecification);
	~CClient();
	int f_Run();
};
inline CClient *g_pClient;
int fg_Specification()
{
	int RunParams = 0;
	NMib::NStorage::TCSharedPointer<CSpecification> pSpecification = new CSpecification;
	pSpecification->f_Register([&]() -> int { return RunParams; }); // W as on the pushed head until the only-owner proof lands (R234)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'RunParams' ends with its scope, but a view of it {{.*}}
	CClient Client(pSpecification);
	return Client.f_Run(); // (Both owners are locals declared after RunParams.)
}
CClient *fg_ClientStored()
{
	int RunParams = 0;
	NMib::NStorage::TCSharedPointer<CSpecification> pSpecification = new CSpecification;
	pSpecification->f_Register([&]() -> int { return RunParams; }); // W: a client that is stored shares it
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'RunParams' ends with its scope, but a view of it (its address, a reference to it or {{.*}}
	static CClient s_Client(pSpecification);
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'pSpecification' ends with its scope, but what is kept here refers to it (given to a {{.*}}
	return &s_Client;
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'pSpecification' ends with its scope, but what a call gives back of it by its declara{{.*}}
}
NMib::NStorage::TCSharedPointer<CSpecification> fg_OwnerReturned()
{
	int RunParams = 0;
	NMib::NStorage::TCSharedPointer<CSpecification> pSpecification = new CSpecification;
	pSpecification->f_Register([&]() -> int { return RunParams; }); // W: the owner is returned
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'RunParams' ends with its scope, but a view of it (its address, a reference to it or {{.*}}
	return pSpecification;
}
