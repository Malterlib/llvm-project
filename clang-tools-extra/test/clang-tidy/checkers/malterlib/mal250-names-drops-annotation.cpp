// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --check-prefixes=CHECK --implicit-check-not='warning:' %s

// The collection rule's boundaries (a capture is reported where the closure is made): a changeable reference or pointer to a collection
// declared DMibActorEntries that crosses a boundary into a declaration that doesn't carry the annotation loses it,
// which is reported there; a declaration that carries it receives it (its own uses are judged where they are written);
// a function declared DMibDropsAnnotation, `fg_Unannotated`, is the one explicit way to hand it on without the
// annotation: what is done through its result isn't judged. On a holder it is allowed and means nothing.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;

void fg_Take(CMap &_Items);
void fg_TakePointer(CMap *_pItems);
void fg_TakeDeclared(DMibActorEntries(Destroy) CMap &_Items);
struct CKeeper { CMap *m_pItems = nullptr; };
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
void fg_TakeState(CState &_State);

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	CMap *mp_pKept = nullptr;
	DMibActorEntries(Destroy) CMap *mp_pDeclared = nullptr;
	CKeeper mp_Keeper;
	CState mp_State;
	TCFunction<void ()> mp_fLater;

	// A parameter.
	void f_P1() { fg_Take(mp_Items); }
	// CHECK: :[[@LINE-1]]:24: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Take', whose parameter '_Items', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_P2() { fg_Take(fg_Unannotated(mp_Items)); }
	void f_P3() { fg_TakePointer(&mp_Items); }
	// CHECK: :[[@LINE-1]]:32: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakePointer', whose parameter '_pItems', which doesn't declare it
	void f_P4() { fg_TakePointer(&fg_Unannotated(mp_Items)); }
	void f_P5() { fg_TakeDeclared(mp_Items); }
	// A function's result.
	CMap &f_R1() { return mp_Items; }
	// CHECK: :[[@LINE-1]]:24: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is returned here by 'f_R1', which doesn't declare it
	CMap &f_R2() { return fg_Unannotated(mp_Items); }
	// A member.
	void f_M1() { mp_pKept = &mp_Items; }
	// CHECK: :[[@LINE-1]]:28: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'mp_pKept', which doesn't declare it
	void f_M2() { mp_pKept = &fg_Unannotated(mp_Items); }
	void f_M3() { mp_pDeclared = &mp_Items; }
	// An aggregate's member.
	void f_A1() { mp_Keeper.m_pItems = &mp_Items; }
	// CHECK: :[[@LINE-1]]:38: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is stored here into 'm_pItems', which doesn't declare it
	void f_A2() { mp_Keeper.m_pItems = &fg_Unannotated(mp_Items); }
	// A capture by a closure that can run later.
	void f_L1() { mp_fLater = [&Items = mp_Items] { (void)Items; }; }
	// CHECK: :[[@LINE-1]]:38: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly
	void f_L2() { mp_fLater = [&Items = fg_Unannotated(mp_Items)] { Items.f_Clear(); }; }
	// A local that isn't the body's (a static one).
	void f_V1() { static CMap *s_pItems = &mp_Items; (void)s_pItems; }
	// CHECK: :[[@LINE-1]]:41: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is bound here to 's_pItems', which doesn't declare it
	void f_V2() { static CMap *s_pItems = &fg_Unannotated(mp_Items); s_pItems->f_Clear(); }
	// What is done through the dropped result isn't judged; the name itself still is.
	void f_D1() { fg_Unannotated(mp_Items).f_Clear(); }
	void f_D2() { mp_Items.f_Clear(); }
	// CHECK: :[[@LINE-1]]:16: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// A holder: passed on, it keeps its member's annotation; dropping it means nothing.
	void f_H1() { fg_TakeState(mp_State); }
	void f_H2() { fg_TakeState(fg_Unannotated(mp_State)); }
};
