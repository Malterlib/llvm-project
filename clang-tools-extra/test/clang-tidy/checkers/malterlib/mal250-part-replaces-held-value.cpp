// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibReplacesHeldValue says what a member function does to the value its object holds, NOTHING of its result (R48): a reference or
// pointer it gives (a variant's `f_Set<1>()`: the alternative it has just constructed) is a part of its object only by
// DMibReturnsPart() on that function too, which its own body is verified against. A function declared DMibReturnsPart() that returns
// it (an optional's `f_GetOrCreate()`) is then verified without the callee's body. Where the callee declares only the first word, the
// report says what to declare. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;
inline int g_Other;
struct CVariantM
{
	template <int tf_iMember>
	DMibReplacesHeldValue DMibReturnsPart() int &f_Set();
	template <int tf_iMember>
	DMibReplacesHeldValue int &f_SetOnly();
	template <int tf_iMember>
	int &f_SetUndeclared();
	DMibReplacesHeldValue DMibReturnsPart() int &f_Held() { m_Held = 0; return m_Held; } // C
	DMibReplacesHeldValue DMibReturnsPart() int &f_ForeignPart() { m_Held = 0; return g_Other; } // W: verified as any function declared so
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'f_ForeignPart' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReplacesHeldValue int &f_Foreign() { m_Held = 0; return g_Other; } // C: declares nothing of its result
	DMibReplacesHeldValue int *f_ForeignPointer() { m_Held = 0; return &g_Other; } // C
	DMibReplacesHeldValue int &f_Given(int &_Given) { m_Held = 0; return _Given; } // C
	int m_Held = 0;
};
struct COptionalM : CVariantM
{
	DMibReturnsPart() int &f_GetOrCreate()
	{
		if (m_Held)
			return m_Held;
		return this->template f_Set<1>(); // C: declared to give a part, the alternative it has just constructed
	}
	DMibReturnsPart() int &f_GetOrCreateOnly()
	{
		if (m_Held)
			return m_Held;
		return this->template f_SetOnly<1>(); // W: nothing says what the result is
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_GetOrCreateOnly' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES: :[[@LINE-25]]:29: note: 'f_SetOnly' is declared only to replace what its object holds (DMibReplacesHeldValue), which says nothing of its result; declare it DMibReturnsPart() too if it gives a part of its object
	}
	DMibReturnsPart() int &f_Undeclared()
	{
		return this->template f_SetUndeclared<1>(); // W: not declared: nothing proves it a part
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Undeclared' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	}
	DMibReturnsPart() int &f_Another(COptionalM &_Other)
	{
		return _Other.template f_Set<1>(); // W: the alternative of ANOTHER object
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'f_Another' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	}
	DMibReturnsPart() int &f_b() { return f_Foreign(); } // W: gives g_Other as a part of itself
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'f_b' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES: :[[@LINE-33]]:29: note: 'f_Foreign' is declared only to replace what its object holds (DMibReplacesHeldValue), which says nothing of its result; declare it DMibReturnsPart() too if it gives a part of its object
	DMibReturnsPart() int *f_Pointer() { return f_ForeignPointer(); } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'f_Pointer' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES: :[[@LINE-35]]:29: note: 'f_ForeignPointer' is declared only to replace what its object holds (DMibReplacesHeldValue), which says nothing of its result; declare it DMibReturnsPart() too if it gives a part of its object
	DMibReturnsPart() int &f_Dereferenced() { return *f_ForeignPointer(); } // W by a pointer, dereferenced
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'f_Dereferenced' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES: :[[@LINE-38]]:29: note: 'f_ForeignPointer' is declared only to replace what its object holds (DMibReplacesHeldValue), which says nothing of its result; declare it DMibReturnsPart() too if it gives a part of its object
	DMibReturnsPart() int *f_Address() { return &f_Foreign(); } // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'f_Address' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES: :[[@LINE-42]]:29: note: 'f_Foreign' is declared only to replace what its object holds (DMibReplacesHeldValue), which says nothing of its result; declare it DMibReturnsPart() too if it gives a part of its object
	DMibReturnsPart() int &f_ThroughLocal() { int &Local = f_Foreign(); return Local; } // W through a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'f_ThroughLocal' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() int *f_ThroughPointer() { int *pLocal = f_ForeignPointer(); return pLocal; } // W through a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'f_ThroughPointer' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() int &f_GivesGiven(int &_Given) { return f_Given(_Given); } // W: what it was given, not declared to be a source
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'f_GivesGiven' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES: :[[@LINE-47]]:29: note: 'f_Given' is declared only to replace what its object holds (DMibReplacesHeldValue), which says nothing of its result; declare it DMibReturnsPart() too if it gives a part of its object
	DMibReturnsPart() int &f_Conditional(bool _b) { return _b ? f_Held() : f_Foreign(); } // W on one arm
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'f_Conditional' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() int &f_HeldThrough() { int &Local = f_Held(); return Local; } // C
	DMibReturnsPart() int &f_HeldArgument(int &_Given) { f_Given(_Given); return m_Held; } // C: the result isn't used
};

// What it costs: the caller believes f_W, so without the report in it another object's entries go under this actor's authority.
struct CState { DMibActorEntries(Destroy) CMap m_Items; int m_n; };
extern CState g_State;
struct CSlot
{
	CState m_State;
	DMibReplacesHeldValue CState &f_Rep() { return g_State; }
	DMibActorPhase(Destroy) DMibReturnsPart() CState &f_W() { return f_Rep(); } // W: the only place where this program can be reported
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'f_W' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:32: note: 'f_Rep' is declared only to replace what its object holds (DMibReplacesHeldValue), which says nothing of its result; declare it DMibReturnsPart() too if it gives a part of its object
	DMibActorPhase(Destroy) DMibReturnsPart() CState &f_Direct() { return g_State; } // W its direct twin
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'f_Direct' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReplacesHeldValue DMibReturnsPart() CState &f_RepPart() { m_State.m_n = 0; return m_State; } // C
	DMibActorPhase(Destroy) DMibReturnsPart() CState &f_Right() { return f_RepPart(); } // C
};
struct CApp : CPhaseActor
{
	CSlot mp_Slot;
	DMibActorPhase(Destroy) void fp_End() { mp_Slot.f_W().m_Items.f_Clear(); mp_Slot.f_Right().m_Items.f_Clear(); } // C: by the declarations
};
