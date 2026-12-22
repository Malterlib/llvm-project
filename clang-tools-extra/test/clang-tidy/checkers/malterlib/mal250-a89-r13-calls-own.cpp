// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// From the thirteenth review's e10-calls-own.cpp (Assignment 89 group 1x).
// e10: R1.1 "a function of the collection whose body calls a removing function on its object, also in a lambda that
// body calls where it is written, at any depth" (CoroutineUtils callsOwnMethod: a CXXOperatorCallExpr whose first
// argument, past implicit nodes, is the LambdaExpr).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
namespace NL
{
	struct CEntry { int m_Value = 0; };
	template <typename T>
	struct TCPool
	{
		T *f_Find(int _Key);
		void f_Clear();
		void f_W1() { [this] { this->f_Clear(); }(); }
		void f_W2() { ([this] { this->f_Clear(); })(); }
		void f_W3() { [this] { this->f_Clear(); }.operator()(); }
		void f_W4() { [this](auto) { this->f_Clear(); }(1); }
		void f_W5() { [this] { [this] { f_Clear(); }(); }(); }
		void f_W6() { [&] { f_Clear(); }(); }
		void f_W7() { [self = this] { self->f_Clear(); }(); }
		void f_W8() { [*this]() mutable { f_Clear(); }(); }
		void f_W9() { auto f = [this] { f_Clear(); }; f(); }
	};
	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
		void f_1() { mp_Pool.f_W1(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_W1' here without the authority of those phases on its own object (names rule N1a)
		void f_2() { mp_Pool.f_W2(); } // W parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_W2' here without the authority of those phases on its own object (names rule N1a)
		void f_3() { mp_Pool.f_W3(); } // W by name
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_W3' here without the authority of those phases on its own object (names rule N1a)
		void f_4() { mp_Pool.f_W4(); } // W a generic lambda called where written
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_W4' here without the authority of those phases on its own object (names rule N1a)
		void f_5() { mp_Pool.f_W5(); } // W two deep
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_W5' here without the authority of those phases on its own object (names rule N1a)
		void f_6() { mp_Pool.f_W6(); } // W [&]
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_W6' here without the authority of those phases on its own object (names rule N1a)
		void f_7() { mp_Pool.f_W7(); } // W an init-capture of this
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_W7' here without the authority of those phases on its own object (names rule N1a)
		void f_8() { mp_Pool.f_W8(); } // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C a copy of the object (*this)
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_W8' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		void f_9() { mp_Pool.f_W9(); } // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C? held in a local, then called (not "where it is written")
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_Pool' is declared to lose entries only in Destroy, but 'f_W9' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
	};
}
