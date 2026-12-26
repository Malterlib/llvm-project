// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=SA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The flag of a phase given back, called beside, and held in what is cleared (R355, R373): each form with the bodies in sight (S) and
// only declared (D), and with every option (A). What isn't declared to be given back is told by its body where that is in sight; what is
// declared so by the declaration alone, also where no member is named. W: a defect, C: right, "?": judged as it can't be told.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#ifdef SEEN
#define B(...) __VA_ARGS__
#else
#define B(...) ;
#endif
#define FL DMibActorPhaseFlag(Destroy) bool m_bGone = false;
bool const &fg_U(bool const &_b) B({ return _b; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:45: warning: '_b' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it {{.*}}
bool const &fg_D(DMibReturnsPart() bool const &_b) B({ return _b; })
bool const &fg_F(DMibForwardsArgument bool const &_b) B({ return _b; })
bool const *fg_UP(bool const &_b) B({ return &_b; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:46: warning: '_b' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it {{.*}}
bool const *fg_DP(DMibReturnsPart() bool const &_b) B({ return &_b; })
bool &fg_CastIn(bool const &_b) B({ return const_cast<bool &>(_b); })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:44: warning: '_b' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it {{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:44: warning: const is taken away here from what '_b' refers to, which its callers may give as const; declare '_b' DMibCastsAwayConst so that they give onl{{.*}}
bool const &fg_Two(DMibReturnsPart() bool const &_a, bool const &_b) B({ return _a; })
template <typename T> T const &fg_T(T const &_v) B({ return _v; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:61: warning: '_v' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it {{.*}}
template <typename T> T const &fg_TD(DMibReturnsPart() T const &_v) B({ return _v; })
struct A01 : CDistributedAppActor { FL bool const &f_Get() const B({ return m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:77: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { const_cast<bool &>(f_Get()) = false; } }; // W getter, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A02 : CDistributedAppActor { FL DMibReturnsPart(m_bGone) bool const &f_Get() const B({ return m_bGone; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // W getter, the member declared
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A03 : CDistributedAppActor { FL DMibReturnsPart() bool const &f_Get() const B({ return m_bGone; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // W getter, declared a part, no member named
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A04 : CDistributedAppActor { FL bool const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:77: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { *const_cast<bool *>(f_Get()) = false; } }; // W a pointer getter, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A05 : CDistributedAppActor { FL DMibReturnsPart(m_bGone) bool const *f_Get() const B({ return &m_bGone; })
	void f() { *const_cast<bool *>(f_Get()) = false; } }; // W a pointer getter, declared
// CHECK-MESSAGES-S: :[[@LINE-1]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A06 : CDistributedAppActor { FL
	void f() { const_cast<bool &>(fg_U(m_bGone)) = false; } }; // W given back, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:13: warning: const is taken away here from what 'fg_U' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: const is taken away here from what 'fg_U' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can{{.*}}
struct A07 : CDistributedAppActor { FL
	void f() { const_cast<bool &>(fg_D(m_bGone)) = false; } }; // W given back, declared
// CHECK-MESSAGES-S: :[[@LINE-1]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A08 : CDistributedAppActor { FL
	void f() { const_cast<bool &>(fg_F(m_bGone)) = false; } }; // W forwarded, declared
// CHECK-MESSAGES-S: :[[@LINE-1]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:13: warning: const is taken away here from what 'fg_F' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-4]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-5]]:13: warning: const is taken away here from what 'fg_F' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-6]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A09 : CDistributedAppActor { FL
	void f() { *const_cast<bool *>(fg_UP(m_bGone)) = false; } }; // W its address, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:14: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:14: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:14: warning: const is taken away here from what 'fg_UP' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:14: warning: const is taken away here from what 'fg_UP' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A10 : CDistributedAppActor { FL
	void f() { *const_cast<bool *>(fg_DP(m_bGone)) = false; } }; // W its address, declared
// CHECK-MESSAGES-S: :[[@LINE-1]]:14: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:14: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:14: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:14: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A11 : CDistributedAppActor { FL
	void f() { fg_CastIn(m_bGone) = false; } }; // W the cast in the callee
// CHECK-MESSAGES-S: :[[@LINE-1]]:32: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:32: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A12 : CDistributedAppActor { FL
	void f() { const_cast<bool &>(fg_T(m_bGone)) = false; } }; // W a template, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:13: warning: const is taken away here from what 'fg_T' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: const is taken away here from what 'fg_T' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is can{{.*}}
struct A13 : CDistributedAppActor { FL
	void f() { const_cast<bool &>(fg_TD(m_bGone)) = false; } }; // W a template, declared
// CHECK-MESSAGES-S: :[[@LINE-1]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A14 : CDistributedAppActor { FL bool m_b2 = false;
	void f() { const_cast<bool &>(fg_Two(m_b2, m_bGone)) = false; } }; // C the other argument
struct A15 : CDistributedAppActor { FL
	void f() { bool const &r = fg_D(m_bGone); const_cast<bool &>(r) = false; } }; // W by a reference
// CHECK-MESSAGES-S: :[[@LINE-1]]:66: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:66: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:66: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:66: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A16 : CDistributedAppActor { FL
	void f() { bool b = fg_U(m_bGone); b = false; (void)b; } }; // C a copy
struct A17 : CPhaseActor { DMibActorEntries(Destroy) TCMap<int, int> mp_I; TCMap<int, int> const &f_Get() const B({ return mp_I; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:124: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { const_cast<TCMap<int, int> &>(f_Get()).f_Clear(); } }; // W a collection, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-4]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-5]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-6]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
struct A18 : CPhaseActor { DMibActorEntries(Destroy) TCMap<int, int> mp_I; DMibReturnsPart(mp_I) TCMap<int, int> const &f_Get() const B({ return mp_I; })
	void f() { const_cast<TCMap<int, int> &>(f_Get()).f_Clear(); } }; // W a collection, declared
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
struct B01 : CDistributedAppActor { FL bool f_Look() const B({ return true; })
	void f() { m_bGone = m_bGone || f_Look(); } }; // C? a const function beside the flag
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
struct B02 : CDistributedAppActor { FL bool f_Look() B({ m_bGone = true; return false; })
	void f() { m_bGone = m_bGone || f_Look(); } }; // W it sets the flag
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
struct B03 : CDistributedAppActor { FL bool f_Look() const B({ return true; })
	void f() { m_bGone |= f_Look(); } }; // C or-ing
struct B04 : CDistributedAppActor { FL bool f_Look() const B({ return true; })
	void f() { if (f_Look()) m_bGone = true; } }; // C the plain way
struct B05 : CDistributedAppActor { FL bool f_Look() const B({ return true; })
	void f() { bool b = f_Look(); m_bGone = m_bGone || b; } }; // C the call before
struct B06 : CDistributedAppActor { FL bool f_Look() const B({ return true; })
	void f() { m_bGone = f_Look() || m_bGone; } }; // C the call first
struct CWr { CWr(int) B({}) bool m_b; ~CWr() B({}) }; struct CImp { CWr m_w{1}; bool m_b = true; }; struct CTr { bool m_b; };
struct B07 : CDistributedAppActor { FL
	void f() { m_bGone = m_bGone || CImp().m_b; } }; // C? an implicit constructor over a written one
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
struct B08 : CDistributedAppActor { FL
	void f() { m_bGone = m_bGone || CTr{true}.m_b; } }; // C an aggregate
struct CCv { bool m_b; operator bool () const B({ return m_b; }) };
struct B09 : CDistributedAppActor { FL CCv m_c;
	void f() { m_bGone = m_bGone || m_c; } }; // C? a conversion
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
bool fg_Free() B({ return true; }) bool fg_Def(bool _b = fg_Free()) B({ return _b; })
struct B10 : CDistributedAppActor { FL
	void f() { m_bGone = m_bGone || fg_Def(); } }; // C? a default argument
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
struct B11 : CDistributedAppActor { FL TCMap<int, int> m_M;
	void f() { m_bGone = m_bGone || m_M.f_FindEqual(3) != nullptr; } }; // C? a collection asked
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
struct CYes { bool m_b; constexpr CYes(bool _b) : m_b(_b) {} constexpr operator bool () const { return m_b; } }; struct CYesD { bool m_b; CYesD(bool _b); operator bool () const; };
struct B12 : CDistributedAppActor { FL
	void f() { m_bGone = CYes(true); } }; // C? a constant of a class
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct CSt { FL void f_Reset() B({ m_bGone = false; }) void f_Ask() const B({ }) static void fs_Clear() B({ }) void f_Clear() const B({ }) };
// CHECK-MESSAGES-S: :[[@LINE-1]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B13 : CDistributedAppActor { CSt m_S;
	void f() { m_S.f_Reset(); } }; // ? a function of the names on a class of ours
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is replaced by its own 'f_Reset' here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-3]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is replaced by its own 'f_Reset' here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-5]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is replaced by its own 'f_Reset' here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-6]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-7]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is replaced by its own 'f_Reset' here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-8]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
struct B14 : CDistributedAppActor { CSt m_S;
	void f() { m_S.f_Clear(); } }; // C the same const
struct B15 : CDistributedAppActor { CSt m_S;
	void f() { m_S.fs_Clear(); } }; // C static
struct B16 : CDistributedAppActor { FL static bool const &fs_Get(B16 const &_o) B({ return _o.m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:92: warning: '_o' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it {{.*}}
	void f() { const_cast<bool &>(fs_Get(*this)) = false; } }; // W a static getter, undeclared
// CHECK-MESSAGES-SA: :[[@LINE-1]]:13: warning: const is taken away here from what 'fs_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is c{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-2]]:13: warning: const is taken away here from what 'fs_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is c{{.*}}
