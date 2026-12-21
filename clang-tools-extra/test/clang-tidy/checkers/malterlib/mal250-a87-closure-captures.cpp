// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// H3: stores into a local before and after the closures that capture it by reference, by copy, by an init-capture
// by reference (`[&rp = p]`: a by-reference capture of the local), two closures, a closure passed on, a coroutine
// lambda, a closure in a template; a store into an element of a captured local array after the capture is a change
// where it is stored. Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency-void.h"
namespace std
{
	template <typename T> void swap(T &_a, T &_b) noexcept { T t = _a; _a = _b; _b = t; }
}
using namespace NMib;
using namespace NMib::NConcurrency;
using namespace NMib::NFunction;
namespace NK
{
	struct CEntry
	{
	};
	using CEntries = TCMap<int, CEntry>;
	struct CHolder
	{
		DMibActorEntries(Destroy) CEntries m_Items;
	};
	struct CTaker
	{
		virtual void f_Take(CEntries *_pItems);
	};
	CTaker *g_pTaker;
	void fg_Keep(TCFunction<void ()> &&_fKeep);
	void fg_Read(CEntries const *_pItems);
	template <typename t_CApp>
	void fg_StoreAfterInTemplate(t_CApp &_App, TCFunction<void ()> &_fKept);

	struct CApp : CPhaseActor
	{
		DMibActorEntries(Destroy) CEntries mp_Items;
		CHolder mp_Holder;
		TCFunction<void ()> mp_fKept;
		TCFunction<void ()> mp_fKept2;
		CEntries *mp_pNull = nullptr;

		void f_S01() { CEntries *p = nullptr; mp_fKept = [&p] { p->f_Clear(); }; p = &mp_Items; } // W: the removal in the closure, or at the store
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S02() { CEntries *p = nullptr; mp_fKept = [&p] { fg_Read(p); }; p = &mp_Items; } // W: the closure only reads [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S03() { CEntries *p = nullptr; mp_fKept = [p] { if (p) p->f_Clear(); }; p = &mp_Items; } // C: captured by copy before the store: null [impl80 (a): the view follows the variable's value]
		void f_S04() { CEntries *p = &mp_Items; mp_fKept = [p] { p->f_Clear(); }; } // W: captured by copy after the store
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S05() { CEntries *p = nullptr; mp_fKept = [&rp = p] { rp->f_Clear(); }; p = &mp_Items; } // W: an init-capture by reference
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S06() { CEntries *p = nullptr; fg_Keep([&p] { p->f_Clear(); }); p = &mp_Items; } // W: a closure passed on
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S07() { CEntries *p = nullptr; mp_fKept = [&p] { g_pTaker->f_Take(p); }; p = &mp_Items; } // W: given away in the body (or at the store)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S08(bool _b) { CEntries *p = nullptr; mp_fKept = [&p] { p->f_Clear(); }; p = _b ? &mp_Items : nullptr; } // W: a conditional store
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S09() { CHolder *p = nullptr; mp_fKept = [&p] { p->m_Items.f_Clear(); }; p = &mp_Holder; } // W: a holder
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
		void f_S10() { CEntries *p = nullptr; mp_fKept = [&] { p->f_Clear(); }; p = &mp_Items; } // W: a default capture by reference
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S11() { CEntries *p = nullptr; mp_fKept = [this, &p] { mp_fKept2 = [&p] { p->f_Clear(); }; }; p = &mp_Items; } // W: nested closures (two closures capture p)
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S12() { CEntries *p = nullptr; mp_fKept = [&p] { p->f_Clear(); }; mp_fKept2 = [&p] { (void)p; }; p = &mp_Items; } // W: two closures
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S13() { CEntries *p = nullptr; mp_fKept = [&p]() -> TCFuture<void> { p->f_Clear(); co_return {}; }; p = &mp_Items; } // W: a coroutine lambda
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S14() { CEntries *p = nullptr; auto fRun = [&p] { p->f_Clear(); }; p = &mp_Items; fRun(); } // W: a closure called in place after the store [impl85 R3 D2, the coordinator's Q-B]
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_S15() { CEntries *p = nullptr; mp_fKept = [&p] { p->f_Clear(); }; p = &mp_Items; p = nullptr; } // W: the closure can run while p holds it? (the maker re-points it before returning; kept closure runs later: dangling L12) -- by H3 the store is followed
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S16() { CEntries *p = nullptr; mp_fKept = [&p] { auto *q = p; q->f_Clear(); }; p = &mp_Items; } // W: through a local of the body
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S17() { CEntries *p = nullptr; mp_fKept = [&p] { auto f = [p] { p->f_Clear(); }; f(); }; p = &mp_Items; } // W: an inner closure by copy
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_S18() { CEntries *p = nullptr; mp_fKept = [&p] { auto f = [&p] { p->f_Clear(); }; f(); }; p = &mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_S19() { CEntries *p = nullptr; mp_fKept = [&p] { p->f_Clear(); }; for (int i = 0; i < 2; ++i) p = &mp_Items; } // W: in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S20() { CEntries *Array[1] = {nullptr}; mp_fKept = [&Array] { Array[0]->f_Clear(); }; Array[0] = &mp_Items; } // W: an element of a local array after the capture
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'mp_Items' is declared to lose entries only in Destroy, but it is bound here to 'Array', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S21() { CEntries *p = nullptr; mp_fKept = [this, &p] { mp_pNull = p; }; p = &mp_Items; } // W: kept in a member in the body (or at the store)
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S22() { CEntries *p = nullptr; mp_fKept = [&p] { (void)p->f_FindEqual(1); }; p = &mp_Items; } // W: the body only looks up [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		DMibActorPhase(Destroy) TCFuture<int> f_S23() { CEntries *p = nullptr; mp_fKept = [&p] { p->f_Clear(); }; p = &mp_Items; co_return 0; } // W: in its phase [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S24() { fg_StoreAfterInTemplate(*this, mp_fKept); } // (the template's instantiation below: a closure in a template's instantiation)
		void f_S25() { CEntries *p = nullptr; auto f = [&p] { p->f_Clear(); }; p = &mp_Items; mp_fKept = f; } // W: copied into a member after the store
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S26() { CEntries *p = nullptr; TCFunction<void ()> fKeep = [&p] { p->f_Clear(); }; p = &mp_Items; mp_fKept = fKeep; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S27() { CEntries *p = nullptr; mp_fKept = [&p]<typename T = int> { p->f_Clear(); }; p = &mp_Items; } // W: a template lambda (instantiated by the wrapper's call)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S28() { CEntries *p = nullptr; mp_fKept = [&p](auto...) { p->f_Clear(); }; p = &mp_Items; } // W: a generic lambda
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S29() { CEntries *p = nullptr; mp_fKept = [&p] { CEntries *q = nullptr; std::swap(p, q); q->f_Clear(); }; p = &mp_Items; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_S30() { CEntries *p = &mp_Items; mp_fKept = [&p] { p->f_Clear(); }; } // W: stored before the capture
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)

		// Closures in member initializers and default member initializers.
		TCFunction<void ()> mp_fDefault = [this] { mp_Items.f_Clear(); }; // W: kept by a default member initializer (T11: not made or ended)
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
		TCFunction<void ()> mp_fInit;
		CApp() : mp_fInit([this] { mp_Items.f_Clear(); }) {} // W: kept in a member by a member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
		CApp(int) { auto fRun = [this] { mp_Items.f_Clear(); }; fRun(); } // C: only called there
		CApp(int, int) { mp_fKept = [this] { mp_Items.f_Clear(); }; } // W: kept
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
		CApp(int, int, int) : CApp() { (void)[this]() -> TCFuture<void> { mp_Items.f_Clear(); co_return {}; }; } // W: a coroutine lambda in a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_Items' is declared to lose entries only in Destroy, but {{.*}}
	};

	template <typename t_CApp>
	void fg_StoreAfterInTemplate(t_CApp &_App, TCFunction<void ()> &_fKept)
	{
		CEntries *p = nullptr;
		_fKept = [&p] { p->f_Clear(); }; // W [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_Items' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		p = &_App.mp_Items; // C: the store (or the body's removal) of an actor's annotated member in a template body [switch R2: reported where the rule puts it]
	}
}
