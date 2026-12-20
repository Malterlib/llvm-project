// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// LB6: a closure made in the body of a generic lambda called in place is part of that body (D2): the lambda expression of
// the closure is in the INSTANTIATED call operator's body, which the maker of the closure is. An iterator captured by it, by
// copy or by reference, is that iterator in its body (impl82 (b)), as in a lambda that isn't generic; so are the
// collection's own captures. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
struct CApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	void f_Copy() { [&](auto) { auto It = mp_M.f_GetIterator(); auto f = [It]() mutable { It.f_Remove(); }; f(); }(0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_Init() { [&](auto) { auto It = mp_M.f_GetIterator(); auto f = [It2 = It]() mutable { It2.f_Remove(); }; f(); }(0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_Ref() { [&](auto) { auto It = mp_M.f_GetIterator(); auto f = [&It] { It.f_Remove(); }; f(); }(0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_Default() { [&](auto) { auto It = mp_M.f_GetIterator(); auto f = [&] { It.f_Remove(); }; f(); }(0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_Plain() { [&] { auto It = mp_M.f_GetIterator(); auto f = [It]() mutable { It.f_Remove(); }; f(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
	void f_Collection() { [&](auto) { auto f = [&] { mp_M.f_Clear(); }; f(); }(0); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_Read() { [&](auto) { auto It = mp_M.f_GetIterator(); auto f = [It]() mutable { (void)(bool)It; }; f(); }(0); } // C
	DMibActorPhase(Destroy) void fp_InPhase() { [&](auto) { auto It = mp_M.f_GetIterator(); auto f = [It]() mutable { It.f_Remove(); }; f(); }(0); } // C
};
