// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// No body of another function is read (R323, R330, R355): each form twice, the body of what is called in sight (...S) and only declared
// (...D), with the same reports at the call. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
inline CD g_D;
inline int g_n;
void fg_Need(DMibStaticStorage CD *_p);
DMibStaticStorage inline CD *g_pSlot = nullptr;
struct CFunction { CFunction(); template <typename F> CFunction(DMibKeepsArgument F const &_f); CFunction(CFunction const &); CFunction &operator = (CFunction const &); ~CFunction(); void *m_p; };
struct CHeld { CFunction m_f; };
inline CHeld const *g_pHeld;

// A flag given back by a getter, by its declaration alone.
struct CForm1S : CDistributedAppActor
{
	DMibActorPhaseFlag(Destroy) bool m_bGone = false;
	DMibReturnsPart(m_bGone) bool const &f_Told() const { return m_bGone; }
	void f_Bad() { const_cast<bool &>(f_Told()) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
};
struct CForm1D : CDistributedAppActor
{
	DMibActorPhaseFlag(Destroy) bool m_bGone = false;
	DMibReturnsPart(m_bGone) bool const &f_Told() const;
	void f_Bad() { const_cast<bool &>(f_Told()) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:46: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
};

// A flag given back by what it is given to, by its declaration alone.
inline bool const &fg_ToldCForm2S(DMibReturnsPart() bool const &_b) { return _b; }
inline bool const *fg_PointerCForm2S(DMibReturnsPart() bool const &_b) { return &_b; }
struct CForm2S : CDistributedAppActor
{
	DMibActorPhaseFlag(Destroy) bool m_bGone = false;
	void f_Reference() { const_cast<bool &>(fg_ToldCForm2S(m_bGone)) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:67: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_Pointer() { *const_cast<bool *>(fg_PointerCForm2S(m_bGone)) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
};
bool const &fg_ToldCForm2D(DMibReturnsPart() bool const &_b);
bool const *fg_PointerCForm2D(DMibReturnsPart() bool const &_b);
struct CForm2D : CDistributedAppActor
{
	DMibActorPhaseFlag(Destroy) bool m_bGone = false;
	void f_Reference() { const_cast<bool &>(fg_ToldCForm2D(m_bGone)) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:67: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:67: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_Pointer() { *const_cast<bool *>(fg_PointerCForm2D(m_bGone)) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:22: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
};

// A function called beside the flag can set it: nothing says that it doesn't. A closure written there is judged by its body.
struct CForm3SState
{
	DMibActorPhaseFlag(Destroy) bool m_bGone = false;
	bool f_Look() const { return true; }
};
struct CForm3SLooks
{
	CForm3SLooks() : m_b(true) {}
	bool m_b;
};
struct CForm3S : CDistributedAppActor
{
	DMibActorPhaseFlag(Destroy) bool m_bGone = false;
	CForm3SState mp_State;
	bool f_Look() const { return true; }
	void f_Call() { m_bGone = m_bGone || f_Look(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:26: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:26: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
	void f_Construct() { m_bGone = m_bGone || CForm3SLooks().m_b; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:31: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:31: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
	void f_OfLocal() { CForm3SState Other = mp_State; mp_State.m_bGone = mp_State.m_bGone || Other.f_Look(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:69: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
	void f_Reads(bool _b) { m_bGone = m_bGone || [&] { return _b; }(); } // C
	void f_Sets() { m_bGone = m_bGone || [&] { m_bGone = true; return false; }(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:26: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:26: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
};
struct CForm3DState
{
	DMibActorPhaseFlag(Destroy) bool m_bGone = false;
	bool f_Look() const;
};
struct CForm3DLooks
{
	CForm3DLooks();
	bool m_b;
};
struct CForm3D : CDistributedAppActor
{
	DMibActorPhaseFlag(Destroy) bool m_bGone = false;
	CForm3DState mp_State;
	bool f_Look() const;
	void f_Call() { m_bGone = m_bGone || f_Look(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:26: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:26: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
	void f_Construct() { m_bGone = m_bGone || CForm3DLooks().m_b; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:31: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:31: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
	void f_OfLocal() { CForm3DState Other = mp_State; mp_State.m_bGone = mp_State.m_bGone || Other.f_Look(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:69: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:69: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set, but what is call{{.*}}
	void f_Reads(bool _b) { m_bGone = m_bGone || [&] { return _b; }(); } // C
	void f_Sets() { m_bGone = m_bGone || [&] { m_bGone = true; return false; }(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:26: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:26: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
};

// What holds a flag cleared.
struct CForm4SState { DMibActorPhaseFlag(Destroy) bool m_bGone = false; };
template <typename T> struct TCCForm4S { void f_Clear() {} bool f_IsSet() const { return true; } T m_v; };
struct CForm4S : CDistributedAppActor
{
	TCCForm4S<CForm4SState> mp_State;
	void f_Clears() { mp_State.f_Clear(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:20: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is replaced by its own 'f_Clear' here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:20: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:20: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is replaced by its own 'f_Clear' here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:20: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
	void f_Asks() { (void)mp_State.f_IsSet(); } // C
};
struct CForm4DState { DMibActorPhaseFlag(Destroy) bool m_bGone = false; };
template <typename T> struct TCCForm4D { void f_Clear(); bool f_IsSet() const; T m_v; };
struct CForm4D : CDistributedAppActor
{
	TCCForm4D<CForm4DState> mp_State;
	void f_Clears() { mp_State.f_Clear(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:20: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is replaced by its own 'f_Clear' here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:20: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:20: warning: 'm_bGone', the flag of a phase, which is only ever set to true, is held by what is replaced by its own 'f_Clear' here (names rule N2, the fla{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-4]]:20: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
	void f_Asks() { (void)mp_State.f_IsSet(); } // C
};

// An assignment that is defaulted outside its class is judged in its own body, one that is defaulted in it at the call.
struct CForm7S { DMibSetInConstructor int m_V = 0; CForm7S(); CForm7S(CForm7S const &); CForm7S &operator = (CForm7S const &); };
CForm7S &CForm7S::operator = (CForm7S const &) = default; // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:46: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'operator=', or given where it can b{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:46: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'operator=', or given where it can b{{.*}}
struct CForm7SIn { DMibSetInConstructor int m_V = 0; CForm7SIn(); CForm7SIn(CForm7SIn const &) {} CForm7SIn &operator = (CForm7SIn const &) = default; };
template <typename T> struct TCCForm7S { DMibSetInConstructor T m_V = 0; TCCForm7S(); TCCForm7S(TCCForm7S const &); TCCForm7S &operator = (TCCForm7S const &); };
template <typename T> TCCForm7S<T> &TCCForm7S<T>::operator = (TCCForm7S const &) = default; // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:80: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'operator=', or given where it can b{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:80: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'operator=', or given where it can b{{.*}}
void fg_Assign(CForm7S &_a, CForm7S const &_b) { _a = _b; } // C
void fg_Assign(CForm7SIn &_a, CForm7SIn const &_b) { _a = _b; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:54: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'fg_Assign', where what holds it is {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:54: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'fg_Assign', where what holds it is {{.*}}
void fg_Assign(TCCForm7S<int> &_a, TCCForm7S<int> const &_b) { _a = _b; } // C
struct CForm7D { DMibSetInConstructor int m_V = 0; CForm7D(); CForm7D(CForm7D const &); CForm7D &operator = (CForm7D const &); };
struct CForm7DIn { DMibSetInConstructor int m_V = 0; CForm7DIn(); CForm7DIn(CForm7DIn const &); CForm7DIn &operator = (CForm7DIn const &) = default; };
template <typename T> struct TCCForm7D { DMibSetInConstructor T m_V = 0; TCCForm7D(); TCCForm7D(TCCForm7D const &); TCCForm7D &operator = (TCCForm7D const &); };
void fg_Assign(CForm7D &_a, CForm7D const &_b) { _a = _b; } // C
void fg_Assign(CForm7DIn &_a, CForm7DIn const &_b) { _a = _b; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:54: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'fg_Assign', where what holds it is {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:54: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'fg_Assign', where what holds it is {{.*}}
void fg_Assign(TCCForm7D<int> &_a, TCCForm7D<int> const &_b) { _a = _b; } // C

// A view in a template argument leaves where the specialization of a function is named.
template <CD **t_pSlot> void fg_UsesCForm8S() { (void)*t_pSlot; }
template <int t_n> void fg_NumberCForm8S() {}
void fg_NamesCForm8S() { fg_UsesCForm8S<&g_pSlot>(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:41: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:41: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
void fg_NamesNumberCForm8S() { fg_NumberCForm8S<1>(); } // C
template <CD **t_pSlot> void fg_UsesCForm8D();
template <int t_n> void fg_NumberCForm8D();
void fg_NamesCForm8D() { fg_UsesCForm8D<&g_pSlot>(); } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:41: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:41: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
void fg_NamesNumberCForm8D() { fg_NumberCForm8D<1>(); } // C

// A part that isn't named can be any flag of the result's type in the object, or in what is given; a member named that holds the flag
// gives it too. Told by the declaration alone, so that what the body gives doesn't matter.
struct CForm9SState { DMibActorPhaseFlag(Destroy) bool m_bGone = false; int m_n = 0; };
struct CForm9S : CDistributedAppActor
{
	CForm9SState mp_State;
	bool mp_bOther = false;
	int mp_n = 0;
	DMibReturnsPart() bool const &f_Any() const { return mp_State.m_bGone; }
	DMibReturnsPart(mp_State) bool const &f_OfState() const { return mp_State.m_bGone; }
	DMibReturnsPart(mp_bOther) bool const &f_Other() const { return mp_bOther; }
	DMibReturnsPart() int const &f_Number() const { return mp_n; }
	static bool const &fs_Of(DMibReturnsPart() CForm9S const &_o) { return _o.mp_State.m_bGone; }
	void f_BadAny() { const_cast<bool &>(f_Any()) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_BadPointer() { bool const *p = &f_Any(); *const_cast<bool *>(p) = false; } // ? silent, as of any getter: its address in a local pointer isn't followed
	void f_BadState() { const_cast<bool &>(f_OfState()) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:54: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:54: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_BadOf() { const_cast<bool &>(fs_Of(*this)) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_GoodOther() { const_cast<bool &>(f_Other()) = false; } // C the member named is no flag
	void f_GoodNumber() { const_cast<int &>(f_Number()) = 1; } // C no flag has the type
	void f_GoodSet() { const_cast<bool &>(f_Any()) = true; } // C only set
	void f_GoodRead() { bool b = f_Any(); b = false; (void)b; } // C a copy
};
struct CForm9SOfBase : CDistributedAppActor
{
	bool mp_bOther = false;
	DMibReturnsPart() bool const &f_Any() const { return mp_bOther; }
	DMibReturnsPart(mp_bOther) bool const &f_Named() const { return mp_bOther; }
	void f_Bad() { const_cast<bool &>(f_Any()) = false; } // W the state of the base has a flag, which it can be
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:45: warning: 'm_bStoppingApp' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:45: warning: 'm_bStoppingApp' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_Good() { const_cast<bool &>(f_Named()) = false; } // C the member is named
};
struct CForm9SNone
{
	bool mp_bOther = false;
	DMibReturnsPart() bool const &f_Any() const { return mp_bOther; }
	void f_Good() { const_cast<bool &>(f_Any()) = false; } // C the object has no flag
};
struct CForm9DState { DMibActorPhaseFlag(Destroy) bool m_bGone = false; int m_n = 0; };
struct CForm9D : CDistributedAppActor
{
	CForm9DState mp_State;
	bool mp_bOther = false;
	int mp_n = 0;
	DMibReturnsPart() bool const &f_Any() const;
	DMibReturnsPart(mp_State) bool const &f_OfState() const;
	DMibReturnsPart(mp_bOther) bool const &f_Other() const;
	DMibReturnsPart() int const &f_Number() const;
	static bool const &fs_Of(DMibReturnsPart() CForm9D const &_o);
	void f_BadAny() { const_cast<bool &>(f_Any()) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:48: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_BadPointer() { bool const *p = &f_Any(); *const_cast<bool *>(p) = false; } // ? silent, as of any getter: its address in a local pointer isn't followed
	void f_BadState() { const_cast<bool &>(f_OfState()) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:54: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:54: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_BadOf() { const_cast<bool &>(fs_Of(*this)) = false; } // W
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:52: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_GoodOther() { const_cast<bool &>(f_Other()) = false; } // C the member named is no flag
	void f_GoodNumber() { const_cast<int &>(f_Number()) = 1; } // C no flag has the type
	void f_GoodSet() { const_cast<bool &>(f_Any()) = true; } // C only set
	void f_GoodRead() { bool b = f_Any(); b = false; (void)b; } // C a copy
};
struct CForm9DOfBase : CDistributedAppActor
{
	bool mp_bOther = false;
	DMibReturnsPart() bool const &f_Any() const;
	DMibReturnsPart(mp_bOther) bool const &f_Named() const;
	void f_Bad() { const_cast<bool &>(f_Any()) = false; } // W the state of the base has a flag, which it can be
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:45: warning: 'm_bStoppingApp' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:45: warning: 'm_bStoppingApp' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set{{.*}}
	void f_Good() { const_cast<bool &>(f_Named()) = false; } // C the member is named
};
struct CForm9DNone
{
	bool mp_bOther = false;
	DMibReturnsPart() bool const &f_Any() const;
	void f_Good() { const_cast<bool &>(f_Any()) = false; } // C the object has no flag
};
