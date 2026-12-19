// RUN: clang-tidy --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" --checks='-*,malterlib-actor-phase' %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck --implicit-check-not='warning:' %s

// The local rule's helper declarations: a helper declared to end (DMibEndsArgument), move from
// (DMibMovesFromArgument) or make an object in (DMibConstructsInPlace) what a parameter designates, or on a member
// function its object, isn't judged in its body for it: each call is (a holder given there needs the authority of its
// member's phases unless it is the caller's own storage). Storage a function declared DMibFreshStorage gives holds
// no object yet: making one there replaces nothing. Undeclared helpers are judged in their bodies as before.
// `// W` reported, `// C` clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
using CMap = NMib::NContainer::TCMap<int, int>;

inline void *operator new(unsigned long, void *_pWhere) noexcept { return _pWhere; }

struct CState { DMibActorEntries(Destroy) CMap m_Items; };

template <typename tf_CObject>
void fg_End(DMibEndsArgument tf_CObject *_pObject) { _pObject->~tf_CObject(); } // C: declared
template <typename tf_CObject>
void fg_EndUndeclared(tf_CObject *_pObject) { _pObject->~tf_CObject(); } // W: judged in its body
// CHECK: :[[@LINE-1]]:47: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended here without
template <typename tf_CObject>
void fg_MoveFrom(DMibMovesFromArgument tf_CObject &_Object) { tf_CObject Taken(static_cast<tf_CObject &&>(_Object)); } // C: declared
template <typename tf_CObject>
void fg_MakeIn(DMibConstructsInPlace void *_pStorage) { new(_pStorage) tf_CObject(); } // C: declared
inline void fg_EndOpaque(DMibEndsArgument void *_pObject) { static_cast<CState *>(_pObject)->~CState(); } // C: declared, through its bytes

template <typename t_CObject>
struct TCSlot
{
	alignas(t_CObject) unsigned char m_Space[sizeof(t_CObject)];
	DMibEndsArgument void f_Destruct() { ((t_CObject *)m_Space)->~t_CObject(); } // C: declared on its object
	DMibConstructsInPlace void f_Construct() { new(m_Space) t_CObject(); } // C: declared on its object
};

struct CAllocation
{
	void *m_pMemory = nullptr;
	void *f_Get() const;
};
DMibFreshStorage CAllocation fg_AllocSafe(unsigned long _Size);
DMibFreshStorage void *fg_Alloc(unsigned long _Size);
void *fg_AllocUndeclared(unsigned long _Size);

// A container declaring its element: what its own code does to what it holds is judged at the calls of its declared
// functions (D7), not in its bodies.
template <typename t_CData>
struct DMibEntryContainer(t_CData) TCPool
{
	t_CData *mp_pData = nullptr;
	DMibRemovesEntries void f_Clear() { fg_EndUndeclared(mp_pData); fp_Drop(mp_pData); } // C: its own code
	void fp_Drop(t_CData *_pData) { _pData->~t_CData(); } // C: its own code
};

// An iterator class declaring itself so: a copy of an iterator is followed.
template <typename t_CData>
struct DMibEntryIterator TCRingIterator
{
	DMibRemovesEntries void f_Remove();
	DMibKeepsEntries void operator ++ ();
	explicit operator bool () const;
};
template <typename t_CData>
struct DMibEntryContainer(t_CData) TCRingOf
{
	DMibGivesEntry TCRingIterator<t_CData> f_GetIterator();
};

// Fresh storage held by a base of what the function made.
struct CAutoDestroyBase
{
	void *f_Get() const;
	void f_Claim();
	void *m_pMemory = nullptr;
};
template <typename t_CAllocator>
struct TCAutoDestroy : CAutoDestroyBase
{
};
struct CAllocator
{
	DMibFreshStorage static TCAutoDestroy<CAllocator> f_AllocSafe(unsigned long _Size);
};
template <typename tf_CObject, typename tf_CAllocator>
tf_CObject *fg_ConstructObject(tf_CAllocator &_Allocator)
{
	auto Memory = _Allocator.f_AllocSafe(sizeof(tf_CObject));
	auto pReturn = new(Memory.f_Get()) tf_CObject(); // C: storage that holds no object yet (also once claimed below)
	Memory.f_Claim();
	return pReturn;
}

struct CApp : CPhaseActor
{
	TCPool<CState> mp_Pool;
	DMibActorEntries(Destroy) TCRingOf<int> mp_Ring;
	void f_Pool() { mp_Pool.f_Clear(); } // W: a container of holders removing, at the call
	// CHECK: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without
	void f_IteratorCopy() { auto It = mp_Ring.f_GetIterator(); auto Copy = It; ++Copy; Copy.f_Remove(); } // W: through a copy of the iterator
	// CHECK: :[[@LINE-1]]:85: warning: 'mp_Ring' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without
	void f_Construct() { CAllocator Allocator; fg_ConstructObject<CState>(Allocator); } // C
	CState mp_State;
	CState *mp_pState = nullptr;
	TCSlot<CState> mp_Slot;

	void f_End() { fg_End(&mp_State); } // W: at the call
	// CHECK: :[[@LINE-1]]:24: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without
	DMibActorPhase(Destroy) void fp_End() { fg_End(&mp_State); } // C: a phase function on its own object
	void f_EndLocal() { CState Local; fg_End(&Local); } // C: the function's own storage
	void f_EndUndeclared() { CState Local; fg_EndUndeclared(&Local); } // C here; the helper's body is judged (above)
	void f_Moves() { fg_MoveFrom(mp_State); } // W: at the call
	// CHECK: :[[@LINE-1]]:31: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is moved out by a function declared to move from it here without
	void f_MakeIn() { fg_MakeIn<CState>(&mp_State); } // W: at the call (its address converted to no class first)
	// CHECK: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without
	void f_Slot() { mp_Slot.f_Destruct(); mp_Slot.f_Construct(); } // W W: at the calls, on its object
	// CHECK: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without
	// CHECK: :[[@LINE-2]]:40: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is made again by a function declared to make an object there here without
	DMibActorPhase(Destroy) void fp_Slot() { mp_Slot.f_Destruct(); mp_Slot.f_Construct(); } // C
	void f_Fresh()
	{
		auto Memory = fg_AllocSafe(sizeof(CState));
		new(Memory.m_pMemory) CState(); // C: storage that holds no object yet
		new(Memory.f_Get()) CState(); // C
		auto *pState = (CState *)Memory.m_pMemory;
		new((void *)pState) CState(); // C
		new(fg_Alloc(sizeof(CState))) CState(); // C
	}
	void f_NotFresh()
	{
		new(mp_pState) CState(); // W: what a pointer member points to (made again, and its address converted to no class)
		// CHECK: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without
		// CHECK: :[[@LINE-2]]:7: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without
		new(fg_AllocUndeclared(sizeof(CState))) CState(); // W: a call's result can be any object
		// CHECK: :[[@LINE-1]]:3: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without
	}
};
