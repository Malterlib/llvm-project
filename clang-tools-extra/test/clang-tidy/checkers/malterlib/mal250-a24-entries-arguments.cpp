// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 24: the arguments of a call on an annotated collection under the
// new engine.
// (1) An entry given by an lvalue (an annotated member, a parameter, a local
// proven by all its stores) to a parameter that is a reference to a pointer
// to the element (`T *const &`, as TCVector's f_Insert takes it): what the
// reference designates, loaded.
// (2) A key, a number or null bound to a reference to non-const (`K &&`, a
// forwarding reference included, `T &&`, `T &`) is reported, as the old
// engine has it (disagreement 9); by value or by reference to const it is a
// key.
// (3) A by-copy capture of a const lambda made with a local that is given
// its value once, an entry: an entry in the closure (as one made with an
// annotated declaration loaded).
#include "malterlib-actor-phase.h"

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
enum class EKind { A, B };
struct CPlainKey { int m_A; EKind m_K; };

namespace NP
{
	template <typename T> struct TCPool
	{
		T *f_GetFirst();
	};
	template <typename T> struct TCPointers
	{
		using value_type = T *;
		void f_InsertRef(T *const &_p);
	};
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		using value_type = T;
		template <typename K> void f_RemoveBy(K &&_Key);
		template <typename K> void f_RemoveByConst(K const &_Key);
		template <typename K> void f_RemoveByValue(K _Key);
		void f_RemovePlain(CPlainKey &&_Key);
		void f_RemovePlainRef(CPlainKey &_Key);
		void f_RemoveNull(decltype(nullptr) _Key);
		void f_RemoveNullRef(decltype(nullptr) &&_Key);
	};
}

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) NP::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NP::TCPointers<CEntry> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) NP::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;

	void f_References(DMibActorEntriesOf(mp_Pool) CEntry *_pGiven, CEntry *_pUnknown)
	{
		mp_Ptrs.f_InsertRef(mp_pCur); // C
		mp_Ptrs.f_InsertRef(_pGiven); // C
		CEntry *pLocal = mp_Pool.f_GetFirst();
		mp_Ptrs.f_InsertRef(pLocal); // C (a false positive of the new engine: the local given to a reference parameter is taken, so it is no candidate of the all-stores proof; the old engine accepts it)
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Ptrs.f_InsertRef(_pUnknown); // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		CEntry Local;
		CEntry *pMixed = mp_Pool.f_GetFirst();
		if (_pUnknown)
			pMixed = &Local;
		mp_Ptrs.f_InsertRef(pMixed); // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
	}

	void f_Keys(CPlainKey &_Key, int _i)
	{
		mp_Free.f_RemoveBy(CPlainKey{}); // W (disagreement 9)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_RemoveBy(_Key); // W (disagreement 9)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_RemoveBy(_i); // W (disagreement 9)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_RemoveBy(nullptr); // W (disagreement 9)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_RemovePlain(CPlainKey{}); // W (disagreement 9)
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_RemovePlainRef(_Key); // W (disagreement 9)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_RemoveNullRef(nullptr); // W (disagreement 9)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		mp_Free.f_RemoveByConst(CPlainKey{}); // C
		mp_Free.f_RemoveByConst(nullptr); // C
		mp_Free.f_RemoveByValue(CPlainKey{}); // C
		mp_Free.f_RemoveByValue(EKind::A); // C
		mp_Free.f_RemoveNull(nullptr); // C
	}

	void f_Captures(CEntry *_pUnknown)
	{
		CEntry *pLooked = mp_Pool.f_GetFirst();
		[this, pLooked] { mp_Ptrs.f_InsertRef(pLooked); }(); // C (the same false positive: the in-place closure's copy given to a reference parameter)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		auto fKept = [this, pLooked] { mp_Ptrs.f_InsertRef(pLooked); }; // C
		fKept();
		CEntry *pOther = _pUnknown;
		auto fOther = [this, pOther] { mp_Ptrs.f_InsertRef(pOther); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be on{{.*}}
		fOther();
	}
};
