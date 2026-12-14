// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs

// Assignment 75, the coordinator's decisions on the definition audit. X3+O4: code that isn't known (a virtual function
// that isn't final, a function pointer the call doesn't resolve) given a holder by a non-const reference gives it away,
// in every function, the functions of its phase and constructors included; an ordinary declared function without a
// body, a change where given. LIM-1: a holder reached through a loaded pointer given to code is judged at that call.
// O2/O3: in a constructor a pointer given by a reference to the pointer, or an iterator given by value or to a function
// whose body isn't seen, is given away. (One given by reference to a body that keeps it isn't yet, nor a pointer given
// by an rvalue reference: the hand-over of Assignment 75.)
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = TCMap<int, int>;
struct CH { DMibActorEntries(Destroy) CMap m_M; };
struct CTaker { virtual void f_Take(CH &_H); };
void fg_Declared(CMap &_M);
struct CMapTaker { virtual void f_Take(CMap &_M); };
void (*g_pfTake)(CH &_H) = nullptr;
void fg_TakePtrRef(CMap *&_p);
void fg_KeepIterator(CMap::CIterator const &_It);
struct CA : CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CH mp_H;
	CA *mp_pOther = nullptr;
	CTaker *mp_pTaker = nullptr;
	DMibActorPhase(Destroy) void f_Virtual() { mp_pTaker->f_Take(mp_H); } // W (given away, also in the phase)
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_M' is given away here, to 'f_Take', where the check can't{{.*}}
	DMibActorPhase(Destroy) void f_Pointer() { g_pfTake(mp_H); } // W (given away)
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_M' is given away here, to 'g_pfTake', where the check can{{.*}}
	CMapTaker *mp_pMapTaker = nullptr;
	DMibActorPhase(Destroy) void f_VirtualMap() { mp_pMapTaker->f_Take(mp_M); } // W (given away, also in the phase)
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_M' is given away here, to 'f_Take', where the check can'{{.*}}
	DMibActorPhase(Destroy) void f_Declared() { fg_Declared(mp_M); } // C (a change, in the phase)
	void f_DeclaredOutside() { fg_Declared(mp_M); } // W (a change)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_M' is declared to lose entries only in Destroy, but is changed here in 'f_DeclaredOutside'{{.*}}
	void f_Loaded() { g_pfTake(mp_pOther->mp_H); } // W (given away at the call)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_M' is given away here, to 'g_pfTake', where the check can{{.*}}
	CA()
	{
		CMap *pM = &mp_M;
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_M' is given away here where the check can't follow it, s{{.*}}
		fg_TakePtrRef(pM); // W (given away)
		auto It = mp_M.f_GetIterator();
		fg_KeepIterator(It); // W (given away)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is given away here, to 'fg_KeepIterator', where the c{{.*}}
	}
};
