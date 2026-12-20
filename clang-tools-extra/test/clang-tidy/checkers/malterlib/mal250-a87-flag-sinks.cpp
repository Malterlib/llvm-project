// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -DWITH_ENTRIES

// The sinks of a holder of a phase flag (the closed list flow::EFlagSink) through every way an object is reached, the
// same pins in a unit with only flags and in one that declares a collection DMibActorEntries (WITH_ENTRIES): the
// scoping of the phase rows by the sinks whose operand isn't proven no holder gives the same reports in both.
// Moved out (also the object of a `&&` member function, a temporary a reference extends), made again or its bytes
// written (also through a `void *` local or an accessor giving `void *`, `fg_MemClear` by reference), ended by
// `delete` (also through a base with a virtual destructor); two holders of one call: each flag. Lines marked W must
// warn, C must stay clean.
// Phase flag holders moved out / remade / ended through every way an object is reached. W: the definition's
// flag bullet ("takes or overwrites it where it is moved out ..., made again where it is (new, construct_at,
// memset) or ended by delete, wherever the check follows the object to"; assigned / swapped / exchanged / cleared
// through its owner: "at what is written there").
#include "malterlib-actor-phase.h"
#ifdef WITH_ENTRIES
#define DItems DMibActorEntries(Destroy) TCMap<int, CEntry> mp_Items;
#define DNameItems() (void)mp_Items.f_FindEqual(1)
#else
#define DItems
#define DNameItems() (void)0
#endif

void *operator new(decltype(sizeof(0)) _Size, void *_pWhere) noexcept;
extern "C" void *memset(void *, int, decltype(sizeof(0)));
extern "C" void *memcpy(void *, void const *, decltype(sizeof(0)));
namespace std
{
	template <typename T, typename... A> T *construct_at(T *_p, A &&..._a) { return ::new ((void *)_p) T(static_cast<A &&>(_a)...); } // C: in the body, of the instantiation given a holder [impl85 R3 section 10 (helper declarations): std::construct_at's own body isn't judged for what its first parameter designates, each call is (f_P05); W before]
	template <typename T> void destroy_at(T *_p) { _p->~T(); } // W: in the body, of the instantiation given a holder
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
	template <typename T, typename U> T exchange(T &_o, U &&_n) { T Old = static_cast<T &&>(_o); _o = static_cast<U &&>(_n); return Old; } // W: in the body, of the instantiation given a holder
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
}
template <typename T> void fg_MemClear(T &_Object);
template <typename T> struct TCUniquePointer
{
	T *m_p = nullptr;
	T &operator*() const { return *m_p; }
	T *operator->() const { return m_p; }
	void f_Clear();
	TCUniquePointer &operator=(decltype(nullptr));
};
using namespace NMib;
using namespace NMib::NConcurrency;

namespace NF
{
	struct CFlagged
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		void f_Consume() &&;
		void f_ConsumeThis(this CFlagged &&_Self);
	};
	struct CStopFlagged
	{
		DMibActorPhaseFlag(StopApp) bool m_bStopping = false;
	};
	struct CDerivedFlags : CFlagged
	{
		int m_Other = 0;
	};
	struct CBaseNoFlag
	{
		virtual ~CBaseNoFlag();
	};
	struct CDerivedVirtual : CBaseNoFlag
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
	};
	struct COwning
	{
		TCUniquePointer<CFlagged> m_pFlags;
	};
	struct CArrayHolder
	{
		CFlagged m_Array[2];
	};
	struct CAnonHolder
	{
		union
		{
			CFlagged m_Flags;
			int m_Raw;
		};
		CAnonHolder();
	};
	struct CPointsOnly
	{
		CFlagged *m_pFlags = nullptr;
	};
	struct CPlain
	{
		int m_Value = 0;
	};
	struct CEntry
	{
	};
	void fg_Take(CFlagged &&_Flags);
	void fg_TakeTwo(CFlagged &&_A, CStopFlagged &&_B);
	void fg_TakeDerived(CDerivedFlags &&_Flags);
	void fg_TakeOwning(COwning &&_Owning);
	void fg_TakeArray(CArrayHolder &&_Holder);
	void fg_TakePoints(CPointsOnly &&_Holder);
	template <typename T> void fg_TakeAny(T &&_Any) { T Kept(static_cast<T &&>(_Any)); }
	void fg_RemakeFlags(CFlagged *_pFlags) { new (_pFlags) CFlagged{}; } // C: what a pointer parameter points to, made again
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
	template <typename T> void fg_RemakeT(T *_p) { new (_p) T{}; } // W: in the body, of the instantiation given a holder
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
	void fg_DeleteFlags(CFlagged *_pFlags) { delete _pFlags; } // W: what a parameter points to, ended
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
	CFlagged g_Flags;
	CFlagged g_Moved = fg_Move(g_Flags); // W: a variable's initializer moves a holder out
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)

	struct CApp : CPhaseActor
	{
		DItems
		CFlagged mp_Flags;
		CFlagged *mp_pFlags = nullptr;
		CFlagged mp_Array[3];
		CDerivedFlags mp_Derived;
		CDerivedVirtual *mp_pDerivedVirtual = nullptr;
		COwning mp_Owning;
		CArrayHolder mp_ArrayHolder;
		CPointsOnly mp_Points;
		CStopFlagged mp_Stop;
		TCUniquePointer<CFlagged> mp_pUnique;
		CFlagged &fp_Flags() { return mp_Flags; }
		CFlagged *fp_PFlags() { return &mp_Flags; }
		void *fp_Bytes() { return &mp_Flags; } // W [switch R3 section 6]
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)

		// Moved out.
		void f_M01() { fg_Take(fg_Move(*mp_pFlags)); } // W: through a pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M02() { CFlagged &rFlags = mp_Flags; fg_Take(fg_Move(rFlags)); } // W: a reference local
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M03() { fg_TakeDerived(fg_Move(mp_Derived)); } // W: a holder by its base
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M04() { fg_Take(fg_Move(mp_Derived)); } // W: the base subobject moved out
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M05(int _i) { fg_Take(fg_Move(mp_Array[_i])); } // W: an array element
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M06() { fg_Take(static_cast<CFlagged &&>(mp_Flags)); } // W: a cast to an rvalue reference
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M07() { CFlagged Moved{fg_Move(mp_Flags)}; } // W: braces
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M08() { auto fKeep = [Moved = fg_Move(mp_Flags)] {}; (void)fKeep; } // W: an init-capture
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M09() { throw fg_Move(mp_Flags); } // W: thrown
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		CFlagged f_M10() { return fg_Move(mp_Flags); } // W: returned by value
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M11() { fg_Move(mp_Flags).f_Consume(); } // W: a && member function's object
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M12() { fg_Move(mp_Flags).f_ConsumeThis(); } // W: an explicit object parameter of rvalue-reference type
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M13() { fg_TakeAny(fg_Move(mp_Flags)); } // W: a forwarding reference
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M14() { fg_TakeOwning(fg_Move(mp_Owning)); } // W: a holder through an owning pointer
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M15() { fg_TakeArray(fg_Move(mp_ArrayHolder)); } // W: a holder of an array of holders
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M16() { fg_TakePoints(fg_Move(mp_Points)); } // C: only points to a holder
		void f_M17() { CFlagged &&rTemp = CFlagged{}; fg_Take(fg_Move(rTemp)); } // C: a temporary whose lifetime is extended is a local [switch R3 section 10]
		void f_M18() { fg_TakeTwo(fg_Move(mp_Flags), fg_Move(mp_Stop)); } // W: two flags (one report or two)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'm_bStopping', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M19() { CFlagged *p = &mp_Flags; CFlagged Moved = fg_Move(*p); } // W: a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M20() { auto Moved = fg_Move(*fp_PFlags()); } // W: an accessor's pointer
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M21() { CFlagged Moved = fg_Move(*mp_pUnique); } // W: what a unique owner owns
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M22() { fg_Take(fg_Move(g_Flags)); } // W: a global
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		DMibActorPhase(Destroy) TCFuture<int> f_M23() { fg_Take(fg_Move(mp_Flags)); co_return 0; } // W: a phase allows no flag clearing
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		TCFuture<CFlagged> f_M24() { co_return fg_Move(mp_Flags); } // W: co_return of a moved holder
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_M25() { auto &&[Flag] = fg_Move(mp_Flags); bool b = Flag; (void)b; } // C: a binding to the xvalue, nothing moved

		// Made again / bytes written.
		void f_P01() { new (mp_pFlags) CFlagged{}; } // C: through a pointer member
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_P02() { new (&fp_Flags()) CFlagged{}; } // C: an accessor's result
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_P03() { fg_RemakeFlags(&mp_Flags); } // C: judged in the helper's body (its line is W)
		void f_P04() { fg_RemakeT(&mp_Flags); } // C: a generic helper, judged in its body (fg_RemakeT)
		void f_P05() { std::construct_at(&mp_Flags); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a function declared to make an object there here (names rule N2, the flags)
		void f_P06() { std::destroy_at(&mp_Flags); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by a function declared to end it here (names rule N2, the flags)
		void f_P07() { memcpy(&mp_Flags, &g_Flags, sizeof(CFlagged)); } // W: bytes written
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_P08() { void *p = &mp_Flags; memset(p, 0, sizeof(CFlagged)); } // W: through a void * local
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_P09() { memset(fp_Bytes(), 0, sizeof(CFlagged)); } // C: through an accessor giving void * [impl85 R3 section 6 and section 10 (helper declarations): a void * carries no type; its conversion is the holder event, judged where it is made (fp_Bytes); W before]
		void f_P10() { void *p = &mp_Flags; new (p) int(0); } // W: another object made where the holder is
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_P11() { fg_MemClear(mp_Flags); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted or written as bytes here (names rule N2, the flags)
		void f_P12() { new (&mp_Derived) CDerivedFlags{}; } // C: a derived holder remade
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_P13() { new (&mp_Owning) COwning{}; } // C: a holder through an owning pointer
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		void f_P14() { new (&mp_Array[1]) CFlagged{}; } // C: an element
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is made again by a placement new here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)

		// Ended.
		void f_D01() { delete fp_PFlags(); } // W: an accessor's pointer
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_D02() { CBaseNoFlag *pBase = mp_pDerivedVirtual; delete pBase; } // W: by its base, a virtual destructor
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_D03() { fg_DeleteFlags(mp_pFlags); } // C: judged in the helper
		void f_D04() { delete mp_pUnique.m_p; } // W: what a unique owner holds
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_D05() { CFlagged *p = mp_pFlags; delete p; } // W: a local copy of the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)

		// The rule's own (assigned, swapped, exchanged, cleared through its owner): at the written target.
		void f_A01() { *mp_pFlags = CFlagged{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A02() { fp_Flags() = CFlagged{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A03() { CFlagged &rFlags = mp_Flags; rFlags = {}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:47: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A04() { auto Old = std::exchange(mp_Flags, CFlagged{}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is exchanged here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A05() { auto Old = std::exchange(*mp_pFlags, CFlagged{}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is exchanged here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A06() { mp_pUnique = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by its owner's reset here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A07() { mp_pUnique.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by its owner's reset here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A08() { mp_Array[0] = CFlagged{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A09() { mp_Derived = CDerivedFlags{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is assigned here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A10() { mp_Flags.~CFlagged(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended here (names rule N2, the flags)
// CHECK-MESSAGES: :[[@LINE-2]]:18: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
		void f_A11() { CFlagged Copy = mp_Flags; Copy = CFlagged{}; } // W: a local copy (the rule names no exemption)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: assigning the object overwrites 'm_bDestroyed', the flag of {{.*}}
	};

	// A lambda, a default member initializer, a template, a coroutine lambda.
	struct CSinks : CPhaseActor
	{
		CFlagged mp_Flags;
		void f_L01() { auto fMove = [this] { fg_Take(fg_Move(mp_Flags)); }; fMove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_L02() { (void)[this]() -> TCFuture<int> { fg_Take(fg_Move(mp_Flags)); co_return 0; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		CFlagged mp_FromGlobal = fg_Move(g_Flags); // W: a default member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_L03() { struct CLocal { void f(CFlagged &_F) { fg_Take(fg_Move(_F)); } }; CLocal().f(mp_Flags); } // W: a local class's member
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		static void fs_L04(CSinks &_This) { fg_Take(fg_Move(_This.mp_Flags)); } // W: a static member function
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_L05(CFlagged &&_Moved = fg_Move(g_Flags)); // (the default argument's move happens at each call) [switch: W, R3 section 6]
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_L06() { f_L05(); } // W: the default argument moves g_Flags out (here or at its declaration)
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
	};
	template <typename T>
	struct TCTemplateSink
	{
		T m_Held;
		void f_Move() { fg_Take(fg_Move(m_Held)); } // W [impl88 D18: an undeclared function of a class template moves its own storage: reported in its body; C before] was: C: an instantiation with CFlagged [switch R3 D7]
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here, in 'f_Move', which isn't declared to end or replace what it holds; declare it (names rule N2, the flags)
	};
	inline void fg_UseTemplate() { TCTemplateSink<CFlagged> Sink; Sink.f_Move(); }
	struct CMemberInit
	{
		CFlagged m_Flags;
		CMemberInit(CFlagged &_Flags) : m_Flags(fg_Move(_Flags)) {} // W: a constructor's member initializer
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
	};
	struct CFlaggedAssignBody
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		CFlaggedAssignBody &operator=(int _Value) { m_bDestroyed = _Value != 0; return *this; } // W: the operator's own write of the flag
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'm_bDestroyed' is the flag of a phase, which is only ever se{{.*}}
	};
	struct CFlaggedAssign
	{
		DMibActorPhaseFlag(Destroy) bool m_bDestroyed = false;
		CFlaggedAssign &operator=(int _Value);
	};
	struct CMore : CPhaseActor
	{
		DItems
		CFlagged mp_Flags;
		CFlaggedAssign mp_Assign;
		void f_X01() { mp_Assign = 0; } // C: an operator= from what holds no flag is no sink; its own write of the flag is reported in its body, not seen here
		CFlaggedAssignBody mp_AssignBody;
		void f_X09() { mp_AssignBody = 0; } // C: the operator's body writes the flag, reported there
		void f_X02() { DNameItems(); fg_MemClear(mp_Flags); } // W: fg_MemClear, in a function that also names a followed member (WITH_ENTRIES: scoped by the member too)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted or written as bytes here (names rule N2, the flags)
		void f_X03() { CFlagged Local; fg_Take(fg_Move(Local)); } // C: a local moved out (the rule names no exemption; Assignment 84 kept locals reported) [switch R2: reported where the rule puts it]
		void f_X04() { void *p = &mp_Flags; DNameItems(); memset(p, 0, sizeof(CFlagged)); } // W: through a void * local, the function scoped by a followed member (WITH_ENTRIES: scoped by the member too)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is converted to an address of no class here (names rule N2, the flags)
		CDerivedVirtual *mp_pDerivedVirtual = nullptr;
		void f_X06() { DNameItems(); CBaseNoFlag *pBase = mp_pDerivedVirtual; delete pBase; } // W: by its base, scoped by a followed member (WITH_ENTRIES: scoped by the member too)
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
		void f_X07() { DNameItems(); fg_Move(mp_Flags).f_Consume(); } // W: a && member function, scoped by a followed member (WITH_ENTRIES: scoped by the member too)
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is moved out here (names rule N2, the flags)
		void f_X08() { DNameItems(); CFlagged &&rTemp = CFlagged{}; fg_Take(fg_Move(rTemp)); } // C: lifetime-extended, scoped (WITH_ENTRIES: scoped by the member too) [switch R3 section 10]
		void f_X05(CBaseNoFlag *_pBase) { delete _pBase; } // W: what a base pointer parameter points to may be CDerivedVirtual, which holds a flag
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_bDestroyed', the flag of a phase, which is only ever set to true, is held by what is ended by delete here (names rule N2, the flags)
	};
}
