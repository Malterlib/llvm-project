// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The local rule: a lambda called where it is written is part of the body (D2), also in a phase function of a class
// template (explicitly or implicitly instantiated: the closure asked about is the instantiation's, not the pattern's),
// a generic lambda, and a lambda with an explicit object parameter (its other parameters are given the call's
// arguments after the closure itself). `this` given to its parameter there is the own object. W: reported, C: clean.
#include "malterlib-actor-phase.h"

using namespace NMib::NConcurrency;
using namespace NMib::NContainer;

struct CEntry
{
	int m_Value = 0;
};

// Explicitly instantiated.
template <typename t_CDummy>
struct TCExplicit : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
	DMibActorPhase(Destroy) void fp_Phase() { [&](TCExplicit *_pApp) { _pApp->mp_Items.f_Remove(1); }(this); } // C
	DMibActorPhase(Destroy) void fp_Generic() { [&](auto *_pApp) { _pApp->mp_Items.f_Remove(1); }(this); } // C
	DMibActorPhase(Destroy) void fp_Self() { [&](this auto &&_fSelf, TCExplicit *_pApp) { _pApp->mp_Items.f_Remove(1); }(this); } // C
	DMibActorPhase(Destroy) void fp_SelfThis() { [&](this auto &&_fSelf) { mp_Items.f_Remove(1); }(); } // C
	DMibActorPhase(Destroy) void fp_Local() { auto fRemove = [&](TCExplicit *_pApp) { _pApp->mp_Items.f_Remove(1); }; fRemove(this); } // C
	void f_Outside() { [&](TCExplicit *_pApp) { _pApp->mp_Items.f_Remove(1); }(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
};
template struct TCExplicit<int>;

// Implicitly instantiated: used through a variable.
template <typename t_CDummy>
struct TCImplicit : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
	DMibActorPhase(Destroy) void fp_Phase() { [&](TCImplicit *_pApp) { _pApp->mp_Items.f_Remove(1); }(this); } // C
	DMibActorPhase(Destroy) void fp_Generic() { [&](auto *_pApp) { _pApp->mp_Items.f_Remove(1); }(this); } // C
	DMibActorPhase(Destroy) void fp_Self() { [&](this auto &&_fSelf, TCImplicit *_pApp) { _pApp->mp_Items.f_Remove(1); }(this); } // C
	DMibActorPhase(Destroy) void fp_Run()
	{
		fp_Phase();
		fp_Generic();
		fp_Self();
	}
};
struct CUser : CPhaseActor
{
	TCImplicit<int> mp_App;
	DMibActorPhase(Destroy) void fp_Use() { mp_App.fp_Run(); }
};

// Not a template: a lambda with an explicit object parameter given `this`.
struct CPlain : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
	DMibActorPhase(Destroy) void fp_Self() { [&](this auto &&_fSelf, CPlain *_pApp) { _pApp->mp_Items.f_Remove(1); }(this); } // C
	DMibActorPhase(Destroy) void fp_SelfSpelled() { auto fRun = [&](this auto &&_fSelf, CPlain *_pApp) { _pApp->mp_Items.f_Remove(1); }; fRun.operator ()(this); } // C
	DMibActorPhase(Destroy) void fp_SelfOther(CPlain *_pOther) { [&](this auto &&_fSelf, CPlain *_pApp) { _pApp->mp_Items.f_Remove(1); }(_pOther); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'mp_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
};
