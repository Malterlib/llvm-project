// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 55 item 3 (the second audit of the phase rule, F7): the representation rule by the closed list of clang's
// cast kinds, whatever the class of the cast expression (a BuiltinBitCastExpr is its own class), and of what an address
// is: `&E`, `this`, `std::addressof(E)`, through the casts that keep the address, `std::launder`, and an unchanged
// local holding one (as the rule follows aliases elsewhere); `std::bit_cast`, the standard library's form of the builtin,
// at its call. The audit's cases R02, R03, R06 (and R07: a laundered address kept as `void *`).

#include "malterlib-actor-phase.h"

namespace std
{
	template <typename t_CTo, typename t_CFrom>
	constexpr t_CTo bit_cast(t_CFrom const &_From) noexcept { return __builtin_bit_cast(t_CTo, _From); }
	template <typename t_CType>
	constexpr t_CType *launder(t_CType *_p) noexcept { return __builtin_launder(_p); }
	template <typename t_CType>
	constexpr t_CType *addressof(t_CType &_Value) noexcept { return __builtin_addressof(_Value); }
}

namespace NRepresentationCasts
{
	using CMap = NMib::NContainer::TCMap<int, int>;
	using uintptr = unsigned long;
	uintptr g_Kept = 0;
	void *g_pKept = nullptr;
	struct CState { DMibActorEntries(Destroy) CMap m_Items; int m_Other = 0; };
	struct CBytes { unsigned char m_Bytes[sizeof(CState)]; };

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		CState mp_State;
		void f_R02() { g_Kept = std::bit_cast<uintptr>(this); } // W: the actor's address through std::bit_cast
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted or written as bytes here without the authority of those phases on its own object (names rule N2)
		void f_R03() { g_Kept = std::bit_cast<uintptr>(&mp_State); } // W: a holder's address through std::bit_cast
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted or written as bytes here without the authority of those phases on its own object (names rule N2)
		void f_R03b() { g_Kept = __builtin_bit_cast(uintptr, &mp_State); } // W: the builtin, its own expression class
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R06() { auto *pState = &mp_State; g_Kept = reinterpret_cast<uintptr>(pState); } // W: through an unchanged local
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R06b() { CApp *pSelf = this; g_Kept = std::bit_cast<uintptr>(pSelf); } // W: the actor's, through a local
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted or written as bytes here without the authority of those phases on its own object (names rule N2)
		void f_R07() { g_pKept = std::launder(&mp_State); } // W: a laundered address kept as void *
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R08() { g_Kept = reinterpret_cast<uintptr>(std::addressof(mp_State)); } // W: std::addressof
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_R09() { reinterpret_cast<CBytes &>(mp_State).m_Bytes[0] = 0; } // W: the object reinterpreted, a reference
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of another class here without the authority of those phases on its own object (names rule N2)
		void f_C01() { auto *pState = &mp_State; pState = nullptr; g_Kept = reinterpret_cast<uintptr>(pState); } // C: pointed elsewhere // STOPPED (the switch): the local rule reports it; the mark says C
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_C02() { g_Kept = std::bit_cast<uintptr>(&mp_State.m_Other); } // C: not a holder
		void f_C03() { CState const *pState = &mp_State; g_Kept = static_cast<uintptr>(pState != nullptr); } // C: a test
		void f_C04() { CState *pState = std::launder(&mp_State); pState->m_Other = 1; } // C: the same object, followed
	};
}
