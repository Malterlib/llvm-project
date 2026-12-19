// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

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
	DMibActorPhase(Destroy) void f_Virtual() { mp_pTaker->f_Take(mp_H); } // C (given away, also in the phase) [switch R1: a holder handed on keeps its annotation]
	DMibActorPhase(Destroy) void f_Pointer() { g_pfTake(mp_H); } // C (given away) [switch R2: reported where the rule puts it]
	CMapTaker *mp_pMapTaker = nullptr;
	DMibActorPhase(Destroy) void f_VirtualMap() { mp_pMapTaker->f_Take(mp_M); } // W (given away, also in the phase)
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'f_Take', whose parameter '_M', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	DMibActorPhase(Destroy) void f_Declared() { fg_Declared(mp_M); } // W (a change, in the phase) [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Declared', whose parameter '_M', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_DeclaredOutside() { fg_Declared(mp_M); } // W (a change)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Declared', whose parameter '_M', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_Loaded() { g_pfTake(mp_pOther->mp_H); } // C (given away at the call) [switch R2: reported where the rule puts it]
	CA()
	{
		CMap *pM = &mp_M; // C [switch R2: reported where the rule puts it]
		fg_TakePtrRef(pM); // C (given away) [switch: W, R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakePtrRef', whose parameter '_p', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		auto It = mp_M.f_GetIterator();
		fg_KeepIterator(It); // W (given away)
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
};
