// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=SA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// The same by the type of the result: whatever it is. W: a defect.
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
struct CAt { bool m_b; void f_Store(bool _b); }; struct CFlB { bool m_x; };
struct B01 : CDistributedAppActor { FL RP void const *f_Get() const B({ return &m_bGone; })
	void f() { *static_cast<bool *>(const_cast<void *>(f_Get())) = false; } }; // W void, by two casts
// CHECK-MESSAGES-S: :[[@LINE-1]]:63: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:63: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:63: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:63: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B02 : CDistributedAppActor { FL void const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:77: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { *(bool *)f_Get() = false; } }; // W void, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct B03 : CDistributedAppActor { FL DMibReturnsPart(m_bGone) void const *f_Get() const B({ return &m_bGone; })
	void f() { *(bool *)f_Get() = false; } }; // W void, the member named
// CHECK-MESSAGES-S: :[[@LINE-1]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B04 : CDistributedAppActor { FL RP char const *f_Get() const B({ return reinterpret_cast<char const *>(&m_bGone); })
	void f() { *const_cast<char *>(f_Get()) = 0; } }; // W? its bytes
// CHECK-MESSAGES-S: :[[@LINE-1]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B05 : CDistributedAppActor { FL RP char const *f_Get() const B({ return (char const *)&m_bGone; })
	void f() { *(bool *)f_Get() = false; } }; // W? its bytes, cast back
// CHECK-MESSAGES-S: :[[@LINE-1]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B06 : CDistributedAppActor { FL RP decltype(auto) f_Get() const { return (m_bGone); }
	void f() { const_cast<bool &>(f_Get()) = false; } }; // W deduced
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B07 : CDistributedAppActor { FL RP bool const (&f_Get() const)[1] B({ return reinterpret_cast<bool const (&)[1]>(m_bGone); })
// CHECK-MESSAGES-S: :[[@LINE-1]]:85: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:85: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { const_cast<bool (&)[1]>(f_Get())[0] = false; } }; // W? an array of one
// CHECK-MESSAGES-S: :[[@LINE-1]]:49: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:49: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:49: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:49: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B08 : CDistributedAppActor { DMibActorPhaseFlag(Destroy) bool m_a[2] = {}; RP bool const (&f_Get() const)[2] B({ return m_a; })
	void f() { const_cast<bool (&)[2]>(f_Get())[0] = false; } }; // W an array of flags given whole
// CHECK-MESSAGES-S: :[[@LINE-1]]:49: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:49: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:49: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:49: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B09 : CDistributedAppActor { FL template <typename T> RP T const &f_Get() const B({ return m_bGone; })
	void f() { const_cast<bool &>(f_Get<bool>()) = false; } }; // W a template
// CHECK-MESSAGES-S: :[[@LINE-1]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:47: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
