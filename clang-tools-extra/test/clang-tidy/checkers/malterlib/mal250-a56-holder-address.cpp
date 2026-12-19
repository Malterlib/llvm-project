// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The address of a holder (an object that holds annotated collections) or of the actor is followed as the
// collection's own aliases are: through a conditional, a local
// pointed elsewhere on some paths only, an offset, a pointer to the pointer, a local array, `std::to_address`, an owning
// pointer's accessor. What it reaches that writes its bytes, makes an object there or ends it (`std::destroy_at`,
// `std::construct_at`, placement `new`, `memset`, `delete`), or views its representation (a cast to `void *` or an
// integer, also `dynamic_cast<void *>`), is a change of each collection it holds. An address that may only be of a
// local holder of its own is not. Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace std
{
	template <typename t_CType>
	void destroy_at(t_CType *_pObject);
	template <typename t_CType>
	t_CType *construct_at(t_CType *_pObject);
	template <typename t_CType>
	constexpr t_CType *to_address(t_CType *_p) noexcept { return _p; }
}
extern "C" void *memset(void *_pDestination, int _Value, unsigned long _Size);
inline void *operator new(unsigned long, void *_pWhere) noexcept { return _pWhere; }

namespace NHolderAddress
{
	using CMap = NMib::NContainer::TCMap<int, int>;
	using uintptr = unsigned long;
	bool fg_Cond();
	uintptr g_Kept = 0;
	void *g_pKept = nullptr;
	struct CState { DMibActorEntries(Destroy) CMap m_Items; int m_Other = 0; };
	template <typename t_CType>
	struct TCUniquePointer
	{
		t_CType *f_Get() const;
		t_CType *operator -> () const;
		t_CType &operator * () const;
		t_CType *f_Detach();
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		CState mp_State;
		TCUniquePointer<CState> mp_pState;

		void f_Q01() { std::destroy_at(&mp_State); } // W: control, the address itself
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authority of those phases on its own object (names rule N2)
		void f_Q02() { CState Scratch; CState *p = fg_Cond() ? &Scratch : &mp_State; std::destroy_at(p); } // W: a conditional
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authority of those phases on its own object (names rule N2)
		void f_Q03() { CState Scratch; CState *p = &mp_State; if (fg_Cond()) p = &Scratch; std::construct_at(p); } // W: on some paths
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is made again by a function declared to make an object there here without the authority of those phases on its own object (names rule N2)
		void f_Q04() { CState Scratch; std::destroy_at(fg_Cond() ? &Scratch : &mp_State); } // W: a conditional given at once
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authority of those phases on its own object (names rule N2)
		void f_Q07() { CState Scratch; CState *p = fg_Cond() ? &Scratch : &mp_State; memset(static_cast<void *>(p), 0, sizeof(CState)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_Q08() { std::destroy_at(mp_pState.f_Get()); } // W: an owning pointer's accessor
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authority of those phases on its own object (names rule N2)
		void f_Q09() { std::destroy_at(&*mp_pState); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authority of those phases on its own object (names rule N2)
		void f_Q10() { new (mp_pState.operator->()) CState{}; } // C: placement new
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2)
// CHECK-MESSAGES: :[[@LINE-2]]:23: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_Q11() { delete mp_pState.f_Get(); } // W: delete
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by delete here without the authority of those phases on its own object (names rule N2)
		void f_R01() { g_pKept = dynamic_cast<void *>(this); } // W: the untyped address
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R04() { g_Kept = reinterpret_cast<uintptr>(&mp_State + 0); } // W: an offset
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R05() { g_Kept = reinterpret_cast<uintptr>(std::to_address(&mp_State)); } // W: given back
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R09() { CState Scratch; CState *p = &Scratch; if (fg_Cond()) p = &mp_State; g_Kept = reinterpret_cast<uintptr>(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R19() { CState *p = &mp_State; CState **pp = &p; std::destroy_at(*pp); } // W: through a pointer to the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authority of those phases on its own object (names rule N2)
		void f_R23() { CState *p = &mp_State; p = p + 0; g_pKept = static_cast<void *>(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R27() { CState *Pointers[] = {&mp_State}; std::destroy_at(Pointers[0]); } // W: a local array's element
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authority of those phases on its own object (names rule N2)

		void f_C01() { CState Scratch; CState *p = &Scratch; std::destroy_at(p); std::construct_at(p); } // C: the scratch object only
		void f_C02() { CState Scratch; std::destroy_at(fg_Cond() ? &Scratch : &Scratch); } // C
		void f_C03() { CState *p = &mp_State; p = nullptr; std::destroy_at(p); } // C: pointed elsewhere on every path // STOPPED (the switch): the local rule reports it; the mark says C
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is ended by a function declared to end it here without the authority of those phases on its own object (names rule N2)
		void f_C04() { CState const *p = &mp_State; g_Kept = p != nullptr; } // C: a test
		void f_C05() { auto *p = dynamic_cast<NMib::NConcurrency::CPhaseActor *>(this); (void)p; } // C: to a class, the same object
		void f_C06() { mp_pState->m_Other = 1; (*mp_pState).m_Other = 2; } // C: a member through the accessor
		DMibActorPhase(Destroy) void f_C07() { std::destroy_at(&mp_State); std::construct_at(&mp_State); } // C: in the phase
	};
}
