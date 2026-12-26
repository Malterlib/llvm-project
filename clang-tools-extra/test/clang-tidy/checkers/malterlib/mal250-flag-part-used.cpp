// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=SA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=DA %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Each way to use what is given, and each object it can be a part of. A member that is named on the way, and that is no flag, is none.
// W: a defect, C: right, P: right, but reported, as the member isn't named.
#include "malterlib-actor-phase.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#else
#define B(...) ;
#endif
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define FL DMibActorPhaseFlag(Destroy) bool m_bGone = false;
#define RP DMibReturnsPart()
typedef unsigned long umint; struct CInc; struct CNum { int m_i; float m_f[3]; }; struct CHasBool { bool m_b; int m_i; }; struct CSt { FL int m_n = 0; }; enum class EByte : unsigned char {}; enum class ENum : int {};
struct C01 : CActor { FL RP signed char const *f_Get() const B({ return (signed char const *)&m_bGone; })
	void f() { *(bool *)f_Get() = false; } }; // W bytes, signed
// CHECK-MESSAGES-S: :[[@LINE-1]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C02 : CActor { FL RP unsigned char const &f_Get() const B({ return reinterpret_cast<unsigned char const &>(m_bGone); })
	void f() { const_cast<unsigned char &>(f_Get()) = 0; } }; // W bytes, a reference
// CHECK-MESSAGES-S: :[[@LINE-1]]:50: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:50: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:50: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:50: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C03 : CActor { FL RP EByte const *f_Get() const B({ return (EByte const *)&m_bGone; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:67: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:67: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { *(bool *)f_Get() = false; } }; // W an enum of bytes
// CHECK-MESSAGES-S: :[[@LINE-1]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C04 : CActor { FL RP CInc const *f_Get() const B({ return (CInc const *)&m_bGone; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:66: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:66: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { *(bool *)f_Get() = false; } }; // W an incomplete class
// CHECK-MESSAGES-S: :[[@LINE-1]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:30: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C05 : CActor { FL RP CActor const &f_Get() const B({ return *this; })
	void f() { static_cast<C05 &>(const_cast<CActor &>(f_Get())).m_bGone = false; } }; // W by a base, the flag named
// CHECK-MESSAGES-S: :[[@LINE-1]]:71: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:71: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:71: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:71: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C06 : CActor { FL RP CActor const *f_Get() const B({ return this; })
	void f() { ((C06 *)f_Get())->m_bGone = false; } }; // W a pointer to a base
// CHECK-MESSAGES-S: :[[@LINE-1]]:39: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:39: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:39: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:39: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C07 : CActor { FL RP CHasBool const &f_Get() const B({ return (CHasBool const &)m_bGone; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:70: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:70: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { const_cast<CHasBool &>(f_Get()).m_b = false; } }; // C a member named that is no flag
struct C08 : CActor { FL CNum m_N; RP CNum const &f_Get() const B({ return m_N; })
	void f() { const_cast<CNum &>(f_Get()).m_i = 0; } }; // C a class without one
struct C09 : CActor { FL double m_d; RP double const &f_Get() const B({ return m_d; })
	void f() { const_cast<double &>(f_Get()) = 0; } }; // P the price: right, but not named: a number
// CHECK-MESSAGES-S: :[[@LINE-1]]:43: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:43: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:43: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:43: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C10 : CActor { FL ENum m_e; RP ENum const &f_Get() const B({ return m_e; })
	void f() { const_cast<ENum &>(f_Get()) = ENum(); } }; // P the price: right, but not named: an enum
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C11 : CActor { FL int *m_p; RP int *const &f_Get() const B({ return m_p; })
	void f() { const_cast<int *&>(f_Get()) = nullptr; } }; // P the price: right, but not named: a pointer
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C12 : CActor { FL RP umint f_Get() const B({ return (umint)&m_bGone; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:35: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'umint' (aka 'unsigned long'), which can't refer t{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:60: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-3]]:35: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'umint' (aka 'unsigned long'), which can't refer t{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-4]]:35: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'umint' (aka 'unsigned long'), which can't refer t{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-5]]:60: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-6]]:35: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'umint' (aka 'unsigned long'), which can't refer t{{.*}}
	void f() { *(bool *)f_Get() = false; } }; // ? a number that carries the address: the declaration is the misuse
// CHECK-MESSAGES-SA: :[[@LINE-1]]:14: warning: a pointer to non-const is made here from 'f_Get', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may b{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-2]]:14: warning: a pointer to non-const is made here from 'f_Get', an integer that isn't declared to hold one (DMibCastsAwayConst), so what it points to may b{{.*}}
struct C13 : CActor { FL RP bool const *f_Get() const B({ return &m_bGone; })
	void f() { bool *p = const_cast<bool *>(f_Get()); *p = false; } }; // W the pointer kept in a local
// CHECK-MESSAGES-S: :[[@LINE-1]]:23: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:23: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:23: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:23: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
void fg_Clear(bool *_p); void fg_Look(bool const *_p);
struct C14 : CActor { FL RP bool const *f_Get() const B({ return &m_bGone; })
	void f() { fg_Clear(const_cast<bool *>(f_Get())); } }; // W the pointer given
// CHECK-MESSAGES-S: :[[@LINE-1]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C15 : CActor { FL RP bool const *f_Get() const B({ return &m_bGone; })
	void f() { if (const_cast<bool *>(f_Get()) == nullptr) return; (void)const_cast<bool *>(f_Get()); fg_Look(const_cast<bool *>(f_Get())); } }; // C only compared, dropped, looked at
struct C16 : CActor { FL RP bool const *f_Get() const B({ return &m_bGone; })
	void f() { *const_cast<bool *>(f_Get()) = true; const_cast<bool *>(f_Get())[0] = true; } }; // C set
struct C17 : CActor { FL RP bool const *f_Get() const B({ return &m_bGone; })
	void f() { const_cast<bool *>(f_Get())[0] = false; } }; // W by an index
// CHECK-MESSAGES-S: :[[@LINE-1]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:44: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C18 : CActor { FL RP void const *f_Get() const B({ return &m_bGone; })
	void f() { *const_cast<bool *>(static_cast<bool const *>(f_Get())) = false; } }; // W the type first, then the const
// CHECK-MESSAGES-S: :[[@LINE-1]]:69: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:69: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:69: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:69: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C19 : CActor { FL RP bool const &f_Get(RP bool const &_o) const B({ return _o; })
	void f(bool _b) { const_cast<bool &>(f_Get(_b)) = false; } }; // W? both the object and a parameter declared
// CHECK-MESSAGES-S: :[[@LINE-1]]:50: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:50: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:50: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:50: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct CBase20 { }; struct C20 : CBase20, CActor { FL static bool const &fs_Of(RP CBase20 const &_o) B({ return static_cast<C20 const &>(_o).m_bGone; })
	void f() { const_cast<bool &>(fs_Of(*this)) = false; } }; // W the parameter is a base of what is given
// CHECK-MESSAGES-S: :[[@LINE-1]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C21b : CActor { RP virtual bool const &f_Get() const B({ static bool b; return b; }) }; struct C21 : C21b { FL RP bool const &f_Get() const override B({ return m_bGone; })
// CHECK-MESSAGES-S: :[[@LINE-1]]:87: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-2]]:87: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return only null, what it na{{.*}}
	void f() { C21b const &o = *this; const_cast<bool &>(o.f_Get()) = false; const_cast<bool &>(f_Get()) = false; } }; // W by the override
// CHECK-MESSAGES-S: :[[@LINE-1]]:103: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:103: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:103: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:103: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C22 : CActor { CSt m_a[2]; RP bool const &f_Get(int i) const B({ return m_a[i].m_bGone; })
	void f() { const_cast<bool &>(f_Get(1)) = false; } }; // W a flag in an array of holders
// CHECK-MESSAGES-S: :[[@LINE-1]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:42: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C23 : CActor { union { CSt m_S; int m_i; }; C23(); ~C23(); RP bool const &f_Get() const B({ return m_S.m_bGone; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // W in a union without a name
// CHECK-MESSAGES-S: :[[@LINE-1]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:41: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
template <typename T> struct TC24 : CActor { FL RP T const &f_Get() const B({ return m_bGone; })
	void f() { const_cast<T &>(f_Get()) = T(); } }; template struct TC24<bool>; // W a template's
// CHECK-MESSAGES-S: :[[@LINE-1]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C25 : CActor { FL static void const *fs_Of(RP void const *_p) B({ return _p; })
	void f() { *(bool *)fs_Of(&m_bGone) = false; } }; // W its address given as void
// CHECK-MESSAGES-S: :[[@LINE-1]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:38: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C26 : CActor { FL static void const *fs_Of(RP void const *_p) B({ return _p; })
	void f() { ((C26 *)fs_Of(this))->m_bGone = false; *(bool *)fs_Of(this) = false; } }; // W the object given as void
// CHECK-MESSAGES-S: :[[@LINE-1]]:43: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-S: :[[@LINE-2]]:73: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-3]]:43: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-4]]:73: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-5]]:43: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-6]]:73: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-7]]:43: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-8]]:73: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C27 { bool m_b = false; RP bool const &f_Get() const B({ return m_b; })
	void f() { const_cast<bool &>(f_Get()) = false; } }; // C no flag in the object
struct C28 : CActor { FL DMibReturnsPart(m_bGone) void const *f_Get() const B({ return &m_bGone; })
	void f() { *static_cast<bool *>(const_cast<void *>(f_Get())) = false; } }; // W named, by two casts
// CHECK-MESSAGES-S: :[[@LINE-1]]:63: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:63: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:63: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:63: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
struct C29 : CActor { FL using P = bool *; RP void const *f_Get() const B({ return &m_bGone; })
	void f() { *P(f_Get()) = false; } }; // W a functional cast
// CHECK-MESSAGES-S: :[[@LINE-1]]:25: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:25: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-SA: :[[@LINE-3]]:25: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-DA: :[[@LINE-4]]:25: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
