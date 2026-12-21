// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The ownership of a local shared owner leaves when the owner is copied into what leaves the function: a member, a global, what
// is returned, also an element of a container reached through one (`_pNotification->m_Watches[Descriptor] = pWatch`, the
// subscript of a member). What it owns then doesn't end with the local, so returning a reference to it is no view of the
// local. A container that is itself a local keeps it only to the end of the function. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CWatch
{
	int m_Value = 0;
};
NMib::NStorage::TCSharedPointer<CWatch> fg_MakeWatch();
struct CNotification
{
	NMib::NContainer::TCMap<int, NMib::NStorage::TCSharedPointer<CWatch>> m_Watches;
};
CWatch &fg_AddWatch(CNotification *_pNotification, int _Descriptor)
{
	NMib::NStorage::TCSharedPointer<CWatch> pWatch = fg_MakeWatch();
	_pNotification->m_Watches[_Descriptor] = pWatch;
	return *pWatch; // C: its ownership went into the notification's map
}
CWatch &fg_AddLocal(int _Descriptor)
{
	NMib::NContainer::TCMap<int, NMib::NStorage::TCSharedPointer<CWatch>> Watches;
	NMib::NStorage::TCSharedPointer<CWatch> pWatch = fg_MakeWatch();
	Watches[_Descriptor] = pWatch;
	return *pWatch; // W: the map is local too
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'pWatch' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
CWatch &fg_NotCopied()
{
	NMib::NStorage::TCSharedPointer<CWatch> pWatch = fg_MakeWatch();
	return *pWatch; // W: it ends with the local
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'pWatch' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
}
