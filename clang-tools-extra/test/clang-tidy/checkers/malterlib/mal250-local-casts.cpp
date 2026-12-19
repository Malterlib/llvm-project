// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --implicit-check-not='warning:' %s

// The local rule: casts. A holder's address reinterpreted as another class (a pointer or a reference: its bytes read
// as another type) is a holder event, as a conversion to no class is; a const view of bytes (`void const *`) made
// changeable and then a collection (of the collection's class or one derived from it) is reported where it is made:
// the rule can't follow it to its name. `// W` reported, `// C` clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;

struct CState { DMibActorEntries(Destroy) CMap m_Items; };
struct CBytes { unsigned char m_Bytes[16]; };
struct CMapDerived : CMap {};
void const *fg_Raw();

struct CApp : CPhaseActor
{
	CState mp_State;

	void f_Pointer() { CBytes *pBytes = reinterpret_cast<CBytes *>(&mp_State); (void)pBytes; } // W
	// CHECK: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of another class here without
	void f_Reference() { reinterpret_cast<CBytes &>(mp_State).m_Bytes[0] = 0; } // W
	// CHECK: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of another class here without
	void f_Const() { CBytes const *pBytes = reinterpret_cast<CBytes const *>(&mp_State); (void)pBytes; } // C: only read
	void f_Made() { static_cast<CMap *>(const_cast<void *>(fg_Raw()))->f_Clear(); } // W
	// CHECK: :[[@LINE-1]]:18: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name
	void f_MadeDerived() { static_cast<CMapDerived *>(const_cast<void *>(fg_Raw()))->f_Clear(); } // W
	// CHECK: :[[@LINE-1]]:25: warning: a pointer to no class is made here a changeable collection, which the names rule can't follow to its name
	void f_MadeConst() { (void)static_cast<CMap const *>(fg_Raw()); } // C: a const view
	void f_UserData(void *_pUser) { static_cast<CMap *>(_pUser)->f_Clear(); } // C: changeable bytes it was given (a C callback's user data)
};
