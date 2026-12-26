// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=SA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A flag of a phase by what is declared to give a part (R373, R390), DMibReturnsPart() without a name too: by the declaration alone, so
// the same with the bodies in sight (S) and only declared (D); with every option (A). A part that isn't named can be any flag in the
// object, whatever the type of the result is. W: a defect, C: right, P: right, but reported, as the member isn't named: naming it answers it.
#include "malterlib-actor-phase.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#else
#define B(...) ;
#endif
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define FL DMibActorPhaseFlag(Destroy) bool m_bGone = false;
#define RP DMibReturnsPart()
struct CSt { FL int m_n = 0; }; struct CPl { bool m_bPlain = false; };
struct A01 : CDistributedAppActor { FL RP bool const &f_Get() const B({ return m_bGone; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // W unnamed
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A02 : CDistributedAppActor { FL RP bool const *f_Get() const B({ return &m_bGone; })
	void f() { *const_cast<bool *>(f_Get()) = false; } }; // W unnamed, a pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A03 : CDistributedAppActor { CSt m_S; RP bool const &f_Get() const B({ return m_S.m_bGone; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // W a flag in a member
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A04 : CDistributedAppActor { CSt m_S; DMibReturnsPart(m_S) bool const &f_Get() const B({ return m_S.m_bGone; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // W the member that holds it named
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A05 : CDistributedAppActor { CSt m_S; RP CSt const &f_Get() const B({ return m_S; })
	void f() { const_cast<CSt &>(f_Get()).m_bGone = false; } }; // W the holder given, unnamed
// CHECK-MESSAGES-S: :[[@LINE-1]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A06 : CDistributedAppActor { CSt m_S; DMibReturnsPart(m_S) CSt const &f_Get() const B({ return m_S; })
	void f() { const_cast<CSt &>(f_Get()).m_bGone = false; } }; // W the holder given, named
// CHECK-MESSAGES-S: :[[@LINE-1]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A07 : CDistributedAppActor { CSt m_S; RP CSt const &f_Get() const B({ return m_S; })
	void f() { const_cast<CSt &>(f_Get()) = CSt(); } }; // W the holder replaced, unnamed
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-3]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-5]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-6]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-7]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-8]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-9]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-10]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-11]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-12]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A08 : CDistributedAppActor { CSt m_S; CSt const &f_Get() const B({ return m_S; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:82: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { const_cast<CSt &>(f_Get()) = CSt(); } }; // W the holder replaced, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-3]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-5]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-6]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-7]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-8]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-9]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-10]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A09 : CDistributedAppActor { CSt m_S; DMibReturnsPart(m_S) CSt const &f_Get() const B({ return m_S; })
	void f() { const_cast<CSt &>(f_Get()) = CSt(); } }; // W the holder replaced, named
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-3]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-5]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-6]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-7]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-8]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-9]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-10]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-11]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-12]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A10 : CPhaseActor { DMibActorEntries(Destroy) TCMap<int, int> mp_I; RP TCMap<int, int> const &f_Get() const B({ return mp_I; })
	void f() { const_cast<TCMap<int, int> &>(f_Get()).f_Clear(); } }; // W a collection, unnamed
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
struct A11 : CPhaseActor { DMibActorEntries(Destroy) TCMap<int, int> mp_I; TCMap<int, int> const &f_Get() const B({ return mp_I; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:124: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { const_cast<TCMap<int, int> &>(f_Get()) = TCMap<int, int>(); } }; // W a collection replaced, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-4]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-5]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-6]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
struct A12 : CPhaseActor { DMibActorEntries(Destroy) TCMap<int, int> mp_I; RP TCMap<int, int> const &f_Get() const B({ return mp_I; })
	void f() { const_cast<TCMap<int, int> &>(f_Get()) = TCMap<int, int>(); } }; // W a collection replaced, unnamed
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f){{.*}}
struct A13 : CDistributedAppActor { FL bool m_bPlain = false; RP bool const &f_Get() const B({ return m_bPlain; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // P the price: right, but not named: a plain bool
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A14 : CDistributedAppActor { FL bool m_bPlain = false; DMibReturnsPart(m_bPlain) bool const &f_Get() const B({ return m_bPlain; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // C the same, named
struct A15 : CDistributedAppActor { FL bool m_bPlain = false; bool const &f_Get() const B({ return m_bPlain; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:100: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { const_cast<bool &>(f_Get()) = false; } }; // C the same, undeclared
// CHECK-MESSAGES-SA: :[[@LINE-1]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-2]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A16 : CDistributedAppActor { FL RP bool const &f_Get() const B({ return m_bGone; })
	void f() { const_cast<bool &>(f_Get()) = true; } }; // C set to true
struct A17 : CDistributedAppActor { FL int m_n; RP int const &f_Get() const B({ return m_n; })
	void f() { const_cast<int &>(f_Get()) = 0; } }; // P the price: right, but not named: a number
// CHECK-MESSAGES-S: :[[@LINE-1]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A18 : CDistributedAppActor { CPl m_S; RP bool const &f_Get() const B({ return m_S.m_bPlain; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // P the price: right, but not named: the flag is the base's
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bStoppingApp' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bStoppingApp' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bStoppingApp' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bStoppingApp' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A19 : CDistributedAppActor { FL static bool const &fs_Of(RP A19 const &_o) B({ return _o.m_bGone; })
	void f() { const_cast<bool &>(fs_Of(*this)) = false; } }; // W a parameter declared the part
// CHECK-MESSAGES-S: :[[@LINE-1]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A20 : CDistributedAppActor { FL RP void const *f_Get() const B({ return &m_bGone; })
	void f() { *(bool *)f_Get() = false; } }; // W? through a void pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A21 : CDistributedAppActor { DMibActorPhaseFlag(Destroy) bool m_a[2] = {}; RP bool const &f_Get(int i) const B({ return m_a[i]; })
	void f() { const_cast<bool &>(f_Get(1)) = false; } }; // W an array of flags
// CHECK-MESSAGES-S: :[[@LINE-1]]:42: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:42: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:42: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:42: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A22 : A01 { void g() { const_cast<bool &>(f_Get()) = false; } }; // W a base's getter
// CHECK-MESSAGES-S: :[[@LINE-1]]:59: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:59: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:59: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:59: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
void fg_23(A01 &_o) { const_cast<bool &>(_o.f_Get()) = false; } // W of another object
// CHECK-MESSAGES-S: :[[@LINE-1]]:54: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:54: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:54: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:54: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A24 : CDistributedAppActor { FL RP bool const &f_Get() const B({ return m_bGone; })
	void f() { bool const &r = f_Get(); const_cast<bool &>(r) = false; } }; // W by a local reference
// CHECK-MESSAGES-S: :[[@LINE-1]]:60: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:60: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:60: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:60: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A25 : CDistributedAppActor { FL RP bool const *f_Get() const B({ return &m_bGone; })
	void f() { bool const *p = f_Get(); *const_cast<bool *>(p) = false; } }; // W by a local pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:61: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:61: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:61: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:61: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct D01 { CSt m_S; }; struct A26 : CDistributedAppActor { D01 m_D; RP D01 const &f_Get() const B({ return m_D; })
	void f() { const_cast<D01 &>(f_Get()).m_S.m_bGone = false; } }; // W a holder of a holder, unnamed
// CHECK-MESSAGES-S: :[[@LINE-1]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
