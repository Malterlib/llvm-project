// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 79 item 1 (the eighth review's F1 and F2; the coordinator's decisions). A closure's by-reference captured
// variables are its out-parameters: what its body stores into a local of its maker it captures by reference reaches the
// maker's local by the closure's store summary at each call of it (as a callee's stores through a reference parameter),
// where the maker follows the local; the store is judged there (ESilent::ClosureOutParameter), when every object of the
// closure (and of each closure between it and the local's function) is used only as the object of a direct call of its
// call operator or captured into a closure so used. What a local captured by reference holds is followed into the
// closure's body at the capture. Captured classes: a class captured by copy carries its source's handle facts into the
// closure; captured by reference into a closure that doesn't leave, it is the maker's object; an init-capture by reference
// designates what it is bound to. W: reported; C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CState { DMibActorEntries(Destroy) CMap m_Items; };
template <typename t_CValue> void fg_TakeIt(t_CValue const &_Value);
void fg_Run(TCFunction<void ()> _f);
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	CState mp_A, mp_B;
	TCMap<int, CState> mp_Plain;
	CState *mp_pKeep = nullptr;
	TCFunction<void ()> mp_fLater;
	// The review's F1 to F5: a local closure called in its maker re-points the maker's pointer local.
	void f_F1() { CState *pCur = &mp_A; auto f = [&] { pCur = &mp_B; }; f(); (void)pCur->m_Items.f_FindEqual(1); } // C
	void f_F2() { CMap *pCur = nullptr; auto f = [&] { pCur = &mp_Items; }; f(); (void)pCur->f_FindEqual(1); } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is bound here to 'pCur', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_F3() { CState *pCur = &mp_A; auto f = [&](int k) { if (auto *pE = mp_Plain.f_FindEqual(k)) pCur = pE; }; f(1); (void)pCur->m_Items.f_FindEqual(1); } // C
	void f_F5() { CState *pCur = &mp_A; auto f = [&] { pCur = &mp_B; }; f(); pCur->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	// What the closure stored reaches the maker's uses.
	void f_S1() { CState *pCur = nullptr; auto f = [&] { pCur = &mp_B; }; f(); pCur->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_S2() { CState *pCur = nullptr; auto f = [&] { pCur = &mp_B; }; f(); mp_pKeep = pCur; } // C [switch R2: reported where the rule puts it]
	// Through a closure that calls it, captured by reference.
	void f_S4() { CState *pCur = nullptr; auto f0 = [&] { pCur = &mp_B; }; auto f1 = [&] { f0(); }; f1(); pCur->m_Items.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_S5() { CState *pCur = nullptr; auto f0 = [&] { pCur = &mp_B; }; auto f1 = [&] { f0(); }; f1(); mp_pKeep = pCur; } // C [switch R2: reported where the rule puts it]
	void f_S13() { CState *pCur = nullptr; auto f0 = [&] { pCur = &mp_B; }; auto f1 = [&] { f0(); }; f1(); (void)pCur->m_Items.f_FindEqual(1); } // C
	// A closure written in a closure.
	void f_S9() { CState *pCur = nullptr; auto f = [&] { auto g = [&] { pCur = &mp_B; }; g(); }; f(); (void)pCur->m_Items.f_FindEqual(1); } // C
	// The closure leaves, is copied, or is given to code: its store stays a keeping.
	void f_S6() { CState *pCur = nullptr; auto f = [&] { pCur = &mp_B; }; fg_Run(f); mp_pKeep = pCur; } // C [switch R2: reported where the rule puts it]
	void f_S7() { CState *pCur = nullptr; mp_fLater = [&] { pCur = &mp_B; }; } // C [switch R2: reported where the rule puts it]
	void f_S10() { CState *pCur = nullptr; auto f = [&] { auto g = [&] { pCur = &mp_B; }; mp_fLater = g; }; f(); } // C [switch R2: reported where the rule puts it]
	void f_S11() { CState *pCur = nullptr; auto f = [&] { pCur = &mp_B; }; auto g = f; g(); mp_pKeep = pCur; } // C [switch R1: a holder handed on keeps its annotation]
	// The review's F2: an iterator captured by reference into a local closure called in its maker.
	void f_R6() { auto It = mp_Items.f_GetIterator(); auto fStep = [&] { ++It; }; fStep(); (void)*It; } // C
	void f_H1() { auto It = mp_Items.f_GetIterator(); auto f = [&] { It.f_Remove(); }; f(); } // W: the capture is that iterator in the closure in place [impl82 R3 D2 (b)2]
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_H2() { auto It = mp_Items.f_GetIterator(); mp_fLater = [&] { ++It; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H6() { auto It = mp_Items.f_GetIterator(); auto f = [&] { fg_TakeIt(It); }; f(); } // W: the closure in place gives the iterator to a const reference, a boundary [impl82 R3 D2, section 10 (iterators at a boundary); C before]
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H9() { auto It = mp_Items.f_GetIterator(); auto f = [&] { ++It; }; auto g = f; g(); (void)*It; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void f_H10() { auto It = mp_Items.f_GetIterator(); auto f = [&] { It.f_Remove(); }; f(); } // C
	// An iterator captured by copy carries its handle facts into the closure.
	void f_H3() { auto It = mp_Items.f_GetIterator(); auto f = [It] { (void)*It; }; f(); } // C
	void f_H4() { auto It = mp_Items.f_GetIterator(); fg_Run([It] { (void)*It; }); } // W: an iterator captured by copy by a closure that leaves is a boundary [impl82 R3 section 10 (iterators at a boundary), D3]
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H5() { auto It = mp_Items.f_GetIterator(); auto f = [It]() mutable { It.f_Remove(); }; f(); } // W: the copy is that iterator in the closure in place [impl82 R3 D2 (b)2]
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_H7() { auto It = mp_Items.f_GetIterator(); fg_Run([It]() mutable { It.f_Remove(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_H8() { auto It = mp_Items.f_GetIterator(); auto f = [It] { fg_TakeIt(It); }; f(); } // W: the closure in place gives the iterator to a const reference, a boundary [impl82 R3 D2, section 10 (iterators at a boundary); C before]
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	// An init-capture by reference designates what it is bound to (the review's c1.cpp G16).
	void f_G16() { mp_fLater = [&Items = mp_Items] { (void)Items.f_FindEqual(1); }; } // W [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_I2() { mp_fLater = [&Items = mp_Items] { Items.f_Clear(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_I3() { auto f = [&Items = mp_Items] { (void)Items.f_FindEqual(1); }; f(); } // C
	void f_I4() { fg_Run([&Items = mp_Items] { Items.f_Remove(1); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void f_I5() { auto f = [&Items = mp_Items] { Items.f_Clear(); }; f(); } // C
	// A pointer local captured by reference into a coroutine closure: judged at the capture.
	void f_C1() { auto *pItems = &mp_Items; (void)[&]() -> TCFuture<CMap *> { co_return pItems; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
};
