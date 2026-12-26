// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=SA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What is written through the cast in another type, flags of other types, a flag in a class that is given whole (R390). W: a defect,
// "W?": one that isn't followed, C: right, P: right, but reported, as the member isn't named.
#include "malterlib-actor-phase.h"
inline void *operator new(__SIZE_TYPE__, void *p) noexcept { return p; }
#ifdef SEEN
#define B(...) __VA_ARGS__
#else
#define B(...) ;
#endif
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define FL DMibActorPhaseFlag(Destroy) bool m_bGone = false;
#define RP DMibReturnsPart()
#define NM(m) DMibReturnsPart(m)
extern "C" void *memcpy(void *, void const *, __SIZE_TYPE__); extern "C" void *memset(void *, int, __SIZE_TYPE__);
struct CSt { FL int m_n = 0; }; struct CPl { int m_i; }; void fg_UndR(CSt &_s); void fg_UndP(CSt *_p); void fg_UndV(void *_p); template <typename T> void fg_Swap(T &a, T &b); typedef __UINTPTR_TYPE__ up; struct CRaw { char m_a[1]; }; struct CUni { union { CRaw m_r; int m_i; }; }; struct CPtr { CSt *m_p; }; struct CAtB { int m_v; void f_Store(bool _b); }; struct CAtom : CAtB { bool f_Load() const; void f_Set(); }; enum class EFl : int { No, Yes }; typedef unsigned char u8t; enum class EU8 : u8t { }; struct CBit { unsigned m_b : 1; };
struct A01 : CActor { FL RP void const *f_Get() const B({ return &m_bGone; })
	void f() { *(int *)f_Get() = 0; } }; // W void, a wide write clears it, unnamed
// CHECK-MESSAGES-S: :[[@LINE-1]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A02 : CActor { FL NM(m_bGone) void const *f_Get() const B({ return &m_bGone; })
	void f() { *(int *)f_Get() = 0; } }; // W the flag named, a wide write
// CHECK-MESSAGES-S: :[[@LINE-1]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A03 : CActor { FL void const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { *(int *)f_Get() = 0; } }; // W undeclared, a wide write
// CHECK-MESSAGES-S: :[[@LINE-1]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A04 : CActor { FL bool const &f_Get() const B({ return m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { (int &)f_Get() = 0; } }; // W undeclared, a reference cast to int
// CHECK-MESSAGES-S: :[[@LINE-1]]:28: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:28: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A05 : CActor { FL NM(m_bGone) bool const &f_Get() const B({ return m_bGone; })
	void f() { (int &)f_Get() = 0; } }; // W named, a reference cast to int
// CHECK-MESSAGES-S: :[[@LINE-1]]:28: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:28: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:28: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:28: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A06 : CActor { FL NM(m_bGone) bool const &f_Get() const B({ return m_bGone; })
	void f() { *(up *)&const_cast<bool &>(f_Get()) = 0; } }; // W named, by its address, wide
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A07 : CActor { FL void const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { *(EFl *)f_Get() = EFl::No; } }; // W undeclared, as an enum
// CHECK-MESSAGES-S: :[[@LINE-1]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A08 : CActor { FL void const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { ((CPl *)f_Get())->m_i = 0; } }; // W? undeclared, as a class without a bool, a member named
// CHECK-MESSAGES-SA: :[[@LINE-1]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-2]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A09 : CActor { FL void const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { ((CBit *)f_Get())->m_b = 0; } }; // W? undeclared, as a bit-field, a member named
// CHECK-MESSAGES-SA: :[[@LINE-1]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-2]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A10 : CActor { FL void const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { *(short *)f_Get() = 0; } }; // W undeclared, 16 bits
// CHECK-MESSAGES-S: :[[@LINE-1]]:31: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:31: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:14: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A11 : CActor { FL void const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { memset(const_cast<void *>(f_Get()), 0, 1); } }; // W undeclared, memset
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:20: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:20: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct A12 : CActor { FL RP void const *f_Get() const B({ return &m_bGone; })
	void f() { memset((int *)f_Get(), 0, 1); } }; // W given as an int pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:20: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct A13 : CActor { FL void const *f_Get() const B({ return &m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { int *p = (int *)f_Get(); *p = 0; } }; // W undeclared, kept as an int pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:22: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:22: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct B01 : CActor { FL RP int const &f_Get() const B({ return reinterpret_cast<int const &>(m_bGone); })
// CHECK-MESSAGES-S: :[[@LINE-1]]:65: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:65: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { const_cast<int &>(f_Get()) = 0; } }; // W? a number result
// CHECK-MESSAGES-S: :[[@LINE-1]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B02 : CActor { FL RP EU8 const &f_Get() const B({ return reinterpret_cast<EU8 const &>(m_bGone); })
// CHECK-MESSAGES-S: :[[@LINE-1]]:65: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:65: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { const_cast<EU8 &>(f_Get()) = EU8(); } }; // W an enum of a byte typedef
// CHECK-MESSAGES-S: :[[@LINE-1]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:40: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B03 : CActor { DMibActorPhaseFlag(Destroy) EFl m_e = EFl::No; RP EFl const &f_Get() const B({ return m_e; })
	void f() { const_cast<EFl &>(f_Get()) = EFl::No; } }; // W the flag is an enum of int
// CHECK-MESSAGES-S: :[[@LINE-1]]:40: warning: 'm_e' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:40: warning: 'm_e' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:40: warning: 'm_e' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:40: warning: 'm_e' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B04 : CActor { DMibActorPhaseFlag(Destroy) EFl m_e = EFl::No; EFl const &f_Get() const B({ return m_e; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:106: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { const_cast<EFl &>(f_Get()) = EFl::No; } }; // W the same undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:40: warning: 'm_e' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:40: warning: 'm_e' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct B05 : CActor { DMibActorPhaseFlag(Destroy) int m_n = 0; RP int const &f_Get() const B({ return m_n; })
	void f() { const_cast<int &>(f_Get()) = 0; } }; // W the flag is an int
// CHECK-MESSAGES-S: :[[@LINE-1]]:40: warning: 'm_n' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:40: warning: 'm_n' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:40: warning: 'm_n' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:40: warning: 'm_n' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B06 : CActor { DMibActorPhaseFlag(Destroy) unsigned m_b : 1 = 0; NM(m_b) void const *f_Get() const;
	void f() { *(bool *)f_Get() = false; } }; // W? a bit-field flag
// CHECK-MESSAGES-S: :[[@LINE-1]]:30: warning: 'm_b' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:30: warning: 'm_b' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:30: warning: 'm_b' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:30: warning: 'm_b' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B07 : CActor { FL bool *m_p = &m_bGone; RP bool *const &f_Get() const B({ return m_p; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f() { *f_Get() = false; } }; // W? a pointer to the flag, nothing cast
struct B08 : CActor { FL RP CRaw const &f_Get() const B({ return (CRaw const &)m_bGone; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:66: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:66: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { const_cast<CRaw &>(f_Get()).m_a[0] = 0; } }; // W? a class of bytes over the flag, a member named
struct B09 : CActor { FL RP CUni const &f_Get() const B({ return (CUni const &)m_bGone; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:66: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:66: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { const_cast<CUni &>(f_Get()).m_r.m_a[0] = 0; } }; // W? a union of bytes over it, a member named
struct B10 : CActor { DMibActorPhaseFlag(Destroy) CAtom m_a; RP CAtom const &f_Get() const B({ return m_a; })
	void f() { const_cast<CAtom &>(f_Get()).f_Store(false); } }; // W an atomic-like flag
// CHECK-MESSAGES-S: :[[@LINE-1]]:42: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:42: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:42: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:42: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B11 : CActor { DMibActorPhaseFlag(Destroy) CAtom m_a; RP CAtB const &f_Get() const B({ return m_a; })
	void f() { const_cast<CAtB &>(f_Get()).f_Store(false); } }; // W its base
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B12 : CActor { DMibActorPhaseFlag(Destroy) CAtom m_a; CAtB const &f_Get() const B({ return m_a; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:99: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { const_cast<CAtB &>(f_Get()).f_Store(false); } }; // W its base, undeclared
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct B13 : CActor { DMibActorPhaseFlag(Destroy) CAtom m_a; RP CAtom const *f_Get() const B({ return &m_a; })
	void f() { const_cast<CAtom *>(f_Get())->f_Store(true); } }; // C set, by a pointer
struct B14 : CActor { DMibActorPhaseFlag(Destroy) CAtom m_a; CAtom const *f_Get() const B({ return &m_a; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:100: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { const_cast<CAtom *>(f_Get())->f_Store(true); } }; // C set, by a pointer, undeclared
// CHECK-MESSAGES-SA: :[[@LINE-1]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-2]]:13: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct B15 : CActor { DMibActorPhaseFlag(Destroy) CAtom m_a; RP CAtom const *f_Get() const B({ return &m_a; })
	void f() { const_cast<CAtom *>(f_Get())->f_Store(false); } }; // W cleared, by a pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:43: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:43: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:43: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:43: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct B16 : CActor { DMibActorPhaseFlag(Destroy) CAtom m_a; RP CAtom const *f_Get() const B({ return &m_a; })
	void f() { bool b = const_cast<CAtom *>(f_Get())->f_Load(); (void)b; } }; // C loaded, by a pointer
struct B17 : CActor { DMibActorPhaseFlag(Destroy) _Atomic(bool) m_a = false; RP _Atomic(bool) const &f_Get() const B({ return m_a; })
	void f() { const_cast<_Atomic(bool) &>(f_Get()) = false; } }; // W the language's atomic
// CHECK-MESSAGES-S: :[[@LINE-1]]:50: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:50: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:50: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:50: warning: 'm_a' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct S01 : CActor { CSt m_S; RP CSt const &f_Get() const B({ return m_S; })
	void f(CSt const &o) { memcpy(&const_cast<CSt &>(f_Get()), &o, sizeof(CSt)); } }; // W the holder by memcpy
// CHECK-MESSAGES-S: :[[@LINE-1]]:32: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:32: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-3]]:32: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:32: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-5]]:32: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-6]]:32: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-7]]:32: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-8]]:32: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
struct S02 : CActor { CSt m_S; RP CSt const &f_Get() const B({ return m_S; })
	void f() { new (&const_cast<CSt &>(f_Get())) CSt; } }; // W placement new
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:18: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-3]]:18: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-5]]:18: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-6]]:18: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-7]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-8]]:18: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-9]]:18: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-10]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-11]]:18: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-12]]:18: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
struct S03 : CActor { CSt m_S; RP CSt const &f_Get() const B({ return m_S; })
	void f(CSt &o) { fg_Swap(const_cast<CSt &>(f_Get()), o); } }; // W swapped
// CHECK-MESSAGES-S: :[[@LINE-1]]:19: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is swapped here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:19: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-3]]:27: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:19: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is swapped here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-5]]:19: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-6]]:27: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-7]]:19: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is swapped here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-8]]:19: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-9]]:27: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-10]]:19: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is swapped here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-11]]:19: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-12]]:27: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct S04 : CActor { CSt m_S; RP CSt const &f_Get() const B({ return m_S; })
	void f() { fg_UndR(const_cast<CSt &>(f_Get())); } }; // W? given whole
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct S05 : CActor { CSt m_S; RP CSt const *f_Get() const B({ return &m_S; })
	void f() { fg_UndP(const_cast<CSt *>(f_Get())); } }; // W? given by a pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:21: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct S06 : CActor { CSt m_S; RP CSt const &f_Get() const B({ return m_S; })
	void f(CSt const &o) { const_cast<CSt &>(f_Get()) = o; } }; // W copied whole
// CHECK-MESSAGES-S: :[[@LINE-1]]:25: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:25: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-3]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:25: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-5]]:25: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-6]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-7]]:25: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-8]]:25: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-9]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-10]]:25: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-11]]:25: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-12]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct S07 : CActor { CSt m_S; RP void const *f_Get() const B({ return &m_S; })
	void f() { *(CSt *)f_Get() = CSt(); } }; // W void, replaced
// CHECK-MESSAGES-S: :[[@LINE-1]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-3]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-5]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-6]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-7]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-8]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-9]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-10]]:13: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-11]]:13: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-12]]:29: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct S08 : CActor { CSt m_S; void f() { fg_UndR(m_S); } }; // W? the direct form of S04
struct S09 : CActor { CSt m_S; void f(CSt const &o) { memcpy(&m_S, &o, sizeof(CSt)); } }; // W the direct form of S01
// CHECK-MESSAGES-S: :[[@LINE-1]]:62: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:62: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:62: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:62: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
struct S10 : CActor { CSt m_S; void f() { new (&m_S) CSt; } }; // W the direct form of S02
// CHECK-MESSAGES-S: :[[@LINE-1]]:43: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:48: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-3]]:43: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:48: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-5]]:43: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-6]]:48: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-7]]:43: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-8]]:48: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, t{{.*}}
struct S11 : CActor { CSt m_S; void f(CSt &o) { fg_Swap(m_S, o); } }; // W the direct form of S03
// CHECK-MESSAGES-S: :[[@LINE-1]]:49: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is swapped here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:49: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-3]]:49: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is swapped here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:49: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-5]]:49: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is swapped here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-6]]:49: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-7]]:49: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is swapped here (names rule N2, the flags){{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-8]]:49: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
struct P01 : CActor { FL wchar_t m_w; RP wchar_t const &f_Get() const B({ return m_w; })
	void f() { const_cast<wchar_t &>(f_Get()) = 0; } }; // P the price: right, but not named: a wide character
// CHECK-MESSAGES-S: :[[@LINE-1]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct P02 : CActor { FL char m_a[4]; RP char const *f_Get() const B({ return m_a; })
	void f() { const_cast<char *>(f_Get())[0] = 0; } }; // P the price: right, but not named: a text
// CHECK-MESSAGES-S: :[[@LINE-1]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct P03 : CActor { FL bool m_b2; RP bool const &f_Get() const B({ return m_b2; })
	bool f() { return const_cast<bool &>(f_Get()); } }; // C only read
struct R01 : CActor { TCVector<CSt> m_v; RP bool const &f_Get() const;
	void f() { const_cast<bool &>(f_Get()) = false; } }; // N a flag in a container: CActor has none of its own?
struct R02 : CActor { FL RP bool const &f_Get() const B({ return m_bGone; })
	void f() { bool const *p = &f_Get(); *const_cast<bool *>(p) = false; } }; // N the address of the result in a local
struct R03 : CActor { FL bool const &f_Get() const B({ return m_bGone; })
// CHECK-MESSAGES-SA: :[[@LINE-1]]:63: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	void f() { bool const *p = &f_Get(); *const_cast<bool *>(p) = false; } }; // N the same undeclared
// CHECK-MESSAGES-SA: :[[@LINE-1]]:40: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-2]]:40: warning: const is taken away here from what 'f_Get' returns, which isn't declared to be a part of what it is given (DMibReturnsPart), so what it is ca{{.*}}
struct CRp { bool *m_p; }; struct R04 : CActor { FL RP CRp f_Get() const B({ return {const_cast<bool *>(&m_bGone)}; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:105: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:86: warning: const is taken away here from the object 'f_Get' is called on, which its callers may have as const; declare the member that changes mutable, {{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:105: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f() { *f_Get().m_p = false; } }; // N a class with a pointer
