// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A holder's OWN member function that replaces what it holds (DMibReplacesHeldValue, or by the names of the lists
// holderReplacingNames), the holder being the class that holds the annotated collection directly: a holder event at
// the call (D7: judged at the call of the declared function), with its body here or not. A class that doesn't hold an
// annotated member by value (a pointer to one, a plain class) has no holder event. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
struct CH
{
	DMibActorEntries(Destroy) CMap m_M;
	void f_Clear();
	void reset();
	void emplace();
	void f_Other();
};
struct CD
{
	DMibActorEntries(Destroy) CMap m_M;
	DMibReplacesHeldValue void f_Renew();
};
struct CPointing
{
	CMap *m_pM = nullptr;
	void f_Clear();
};
struct CPlain
{
	int m_V = 0;
	void f_Clear();
};
struct CArray
{
	DMibActorEntries(Destroy) CMap m_Ms[2];
	void f_Clear();
};
struct CApp : NMib::NConcurrency::CActor
{
	CH mp_H;
	CD mp_D;
	CPointing mp_Pointing;
	CPlain mp_Plain;
	CArray mp_Array;
	void f_Run()
	{
		mp_H.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Clear' here without the authority of those phases on its own object (names rule N2)
		mp_H.reset(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'reset' here without the authority of those phases on its own object (names rule N2)
		mp_H.emplace(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'emplace' here without the authority of those phases on its own object (names rule N2)
		mp_D.f_Renew(); // W: declared
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Renew' here without the authority of those phases on its own object (names rule N2)
		mp_Array.f_Clear(); // W: an array of annotated members held by value
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_Ms' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Clear' here without the authority of those phases on its own object (names rule N2)
		mp_H.f_Other(); // C: not a replacing name, not declared: not seen
		mp_Pointing.f_Clear(); // C: not by value
		mp_Plain.f_Clear(); // C
	}
	DMibActorPhase(Destroy) void fp_InPhase()
	{
		mp_H.f_Clear(); // C
		mp_D.f_Renew(); // C
		mp_Array.f_Clear(); // C
	}
};
