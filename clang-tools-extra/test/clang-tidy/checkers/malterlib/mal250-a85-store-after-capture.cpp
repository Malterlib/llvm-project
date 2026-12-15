// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 85 item 2 (D1 of the ninth review, the coordinator's decision): a view stored into a pointer local after
// a closure that leaves captured that local by reference is followed into the closure's body, as what the local holds:
// silent at the store when the closure's root is analysed with everything the maker stores into the local; what the
// body does with it is judged there. Reported at the store otherwise: the closure is a coroutine lambda, more than one
// closure captures the local, or the closure can't name what is stored. W: reported, C: not.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Items;
	TCFunction<void ()> mp_fKept;
	TCFunction<void ()> mp_fOther;
	TCFunction<TCFuture<int> ()> mp_fCoroutine;

	// The body only reads: nothing to report.
	void f_S1() { CMap *p = nullptr; mp_fKept = [&p] { (void)p; }; p = &mp_Items; } // C

	// The body removes through it: reported in the body.
	void f_S2()
	{
		CMap *p = nullptr;
		mp_fKept = [&p]
			{
				p->f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:5: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
			}
		;
		p = &mp_Items; // C: followed into the body
	}

	// Stored on one way, after the capture.
	void f_S3(bool _bItems)
	{
		CMap *p = nullptr;
		mp_fKept = [&p]
			{
				if (p)
					p->f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:6: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
			}
		;
		if (_bItems)
			p = &mp_Items; // C: followed into the body
	}

	// A coroutine lambda: not followed (its co_return of a capture isn't judged): at the store.
	void f_S4()
	{
		CMap *p = nullptr;
		mp_fCoroutine = [&p]() -> TCFuture<int> { (void)p; co_return 0; };
		p = &mp_Items; // W
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'mp_Items' is put here in 'p', which a lambda captures by re{{.*}}
	}

	// Two closures capture it: at the store.
	void f_S5()
	{
		CMap *p = nullptr;
		mp_fKept = [&p] { (void)p; };
		mp_fOther = [&p] { (void)p; };
		p = &mp_Items; // W
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'mp_Items' is put here in 'p', which a lambda captures by re{{.*}}
	}

	// What the closure can't name (another actor's collection through a parameter): at the store.
	void f_S6(CApp *_pOther)
	{
		CMap *p = nullptr;
		mp_fKept = [&p] { (void)p; };
		p = &_pOther->mp_Items; // W
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'mp_Items' is put here in 'p', which a lambda captures by re{{.*}}
	}

	// Made in a function of the phases: the body runs in them.
	DMibActorPhase(Destroy) void f_S7()
	{
		CMap *p = nullptr;
		mp_fKept = [&p]
			{
				p->f_Clear(); // C
			}
		;
		p = &mp_Items; // C
	}
};
