// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A replacement of what a class holds by value is seen by declaration, with the function's body here or not, never by
// that body: a member function declared DMibReplacesHeldValue, or, for a class that can't be annotated, one named by
// holderReplacingNames (f_Reset, f_Clear, f_CreateNew, ...), called on a class that is no container and holds a
// holder's members by value, ends the holder at the call. An undeclared one isn't seen (the stated limit). Assignment,
// an explicit destructor call and a placement new are events by their kind. Lines marked W must warn, C must stay clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;

inline void *operator new(decltype(sizeof(0)), void *_pWhere) noexcept { return _pWhere; }

struct CHolder
{
	DMibActorEntries(Destroy) TCMap<int, int> m_Items;
};

template <typename t_CValue>
struct TCDeclared
{
	t_CValue m_Value;
	DMibReplacesHeldValue void f_Renew() { m_Value = t_CValue{}; }
};
template <typename t_CValue>
struct TCNamed
{
	t_CValue m_Values[2];
	void f_Reset() { m_Values[0] = t_CValue{}; }
};
template <typename t_CValue>
struct TCUndeclared
{
	t_CValue m_Value;
	void f_Renew() { m_Value = t_CValue{}; }
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here, in 'f_Renew', which isn't declared to end or replace what it holds (DMibReplacesHeldValue, a name of holderReplacingNames, or a removing declaration of a container), so its callers can't be judged; declare it (names rule N2)
};
template <typename t_CValue>
struct TCPointing
{
	t_CValue *m_pValue = nullptr;
	DMibReplacesHeldValue void f_Renew();
};

struct CApp : CActor
{
	TCDeclared<CHolder> mp_Declared;
	TCNamed<CHolder> mp_Named;
	TCUndeclared<CHolder> mp_Undeclared;
	TCPointing<CHolder> mp_Pointing;
	CHolder mp_Array[2];
	CHolder mp_Value;

	void f_DeclaredWithBody() { mp_Declared.f_Renew(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Renew' here without the authority of those phases on its own object (names rule N2)
	void f_NamedWithBody() { mp_Named.f_Reset(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Reset' here without the authority of those phases on its own object (names rule N2)
	void f_Undeclared() { mp_Undeclared.f_Renew(); } // C: the replacement is seen only by declaration
	void f_Pointing() { mp_Pointing.f_Renew(); } // W [impl88 D18: declared by its name or declaration, judged at the call; C before] was: C: holds a pointer, not the holder
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Renew' here without the authority of those phases on its own object (names rule N2)
	DMibActorPhase(Destroy) void f_InPhase() { mp_Declared.f_Renew(); } // C
	void f_AssignElement(int _i) { mp_Array[_i] = CHolder(); } // W: an assignment, by its kind
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	void f_Destroy() { mp_Value.~CHolder(); } // W: an explicit destructor call
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own object (names rule N2)
	void f_Placement() { new (&mp_Value) CHolder(); } // W: a placement new
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2)
// CHECK-MESSAGES: :[[@LINE-2]]:28: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
};
