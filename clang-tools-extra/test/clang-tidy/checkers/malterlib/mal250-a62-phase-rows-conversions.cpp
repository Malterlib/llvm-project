// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Hand-outs of the phase rows and the conversions of an
// address of the actor, of a holder or of the member (decided: to an integer, to `void *` or another type's pointer
// that isn't to const, by a cast, `__builtin_bit_cast`, `std::bit_cast` or `dynamic_cast<void *>`: a view of the
// representation, a hand-out where formed; to a pointer to const, `const void *` included (`memcpy`'s source): a read;
// `std::launder`, `std::to_address`, `__builtin_launder`, `std::addressof` give back what they are given: followed).
// (a) A reference or pointer member's default member initializer bound to the member, also where no constructor of the
// unit runs it: given away at the initializer's expression. (d) A member named only by a pointer declared
// DMibActorEntryCleared given a callable: given away, directly and through an owner. W: reported, C: not.
#include "malterlib-actor-phase.h"
namespace std
{
	template <typename t_CTo, typename t_CFrom>
	t_CTo bit_cast(t_CFrom const &_From) { return __builtin_bit_cast(t_CTo, _From); }
	template <typename t_CType>
	t_CType *launder(t_CType *_pValue) { return __builtin_launder(_pValue); }
	template <typename t_CType>
	t_CType *to_address(t_CType *_pValue) { return _pValue; }
	template <typename t_CType>
	t_CType *addressof(t_CType &_Value) { return __builtin_addressof(_Value); }
}
extern "C" void *memcpy(void *_pTo, void const *_pFrom, unsigned long _Size);
namespace NConv
{
	struct CE { int m_V = 0; };
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
	};
	template <typename t_CValue>
	struct TCLinkedList
	{
		t_CValue &f_GetFirst();
		void f_Remove(t_CValue &_Member);
		void f_Clear();
		template <typename tf_CCompare>
		void f_Sort(tf_CCompare &&_Compare);
	};
	template <typename t_CType>
	struct TCUniquePointer
	{
		t_CType *m_p = nullptr;
		t_CType &operator*() const;
		t_CType *operator->() const;
	};
	using CMap = TCMap<int, CE>;
	struct CState
	{
		DMibActorEntries(Destroy) CMap m_Items;
	};
	struct CVirtualState
	{
		virtual ~CVirtualState();
		DMibActorEntries(Destroy) CMap m_Items;
	};
	struct CUnrelated
	{
		int m_X = 0;
	};
	extern void *g_pKept;
	extern void const *g_pcKept;
	extern unsigned long g_Kept;
	extern CUnrelated *g_pUnrelated;

	struct CDefaults : NMib::NConcurrency::CActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		CMap &mp_rAlias = mp_Map; // W (no constructor of the unit runs it)
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into the member 'mp_rAlias', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		CMap *mp_pAlias = &mp_Map; // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is stored here into the member 'mp_pAlias', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		CMap const &mp_rConst = mp_Map; // C
		CMap const *mp_pConst = &mp_Map; // C
	};

	struct CApp : NMib::NConcurrency::CActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		CState mp_State;
		CVirtualState mp_VirtualState;

		// The actor's own address.
		void f_T01() { g_Kept = reinterpret_cast<unsigned long>(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_T02() { g_Kept = std::bit_cast<unsigned long>(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_Map' is declared to lose entries only in Destroy, but what holds it is converted or written as bytes here without the authority of those phases on its own object (names rule N2)
		void f_T03() { g_Kept = __builtin_bit_cast(unsigned long, this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_T04() { g_Kept = (unsigned long)this; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_T05() { g_pUnrelated = reinterpret_cast<CUnrelated *>(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Map' is declared to lose entries only in Destroy, but what holds it is converted to an address of another class here without the authority of those phases on its own object (names rule N2)
		void f_T06() { g_pKept = static_cast<void *>(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_Map' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_T07() { g_pcKept = static_cast<void const *>(this); } // C
		void f_T08() { g_pUnrelated = __builtin_bit_cast(CUnrelated *, this); } // W [impl85 R3 section 10 (reinterpretation): a pointer's bits read as another class's pointer]
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Map' is declared to lose entries only in Destroy, but what holds it is converted to an address of another class here without the authority of those phases on its own object (names rule N2)
		// A holder's address.
		void f_H01() { g_Kept = reinterpret_cast<unsigned long>(&mp_State); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_H02() { g_Kept = std::bit_cast<unsigned long>(&mp_State); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted or written as bytes here without the authority of those phases on its own object (names rule N2)
		void f_H03() { g_Kept = __builtin_bit_cast(unsigned long, &mp_State); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_H04() { g_pKept = static_cast<void *>(&mp_State); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_H05() { g_pcKept = static_cast<void const *>(&mp_State); } // C
		void f_H06() { unsigned long Kept = 0; memcpy(&Kept, &mp_State, sizeof(Kept)); (void)Kept; } // C: memcpy FROM it
		void f_H07() { memcpy(&mp_State, &g_Kept, sizeof(g_Kept)); } // W: memcpy INTO it (also at the conversion to void *)
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_H08() { g_pKept = dynamic_cast<void *>(&mp_VirtualState); } // W (also where the holder's address is kept)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		void f_H09() { g_pcKept = dynamic_cast<void const *>(&mp_VirtualState); } // C
		void f_H10() { CState *pState = std::launder(&mp_State); (void)pState; } // C
		void f_H11() { CState *pState = std::to_address(&mp_State); (void)pState; } // C
		void f_H12() { CState *pState = __builtin_launder(&mp_State); (void)pState; } // C
		void f_H13() { CState *pState = std::addressof(mp_State); (void)pState; } // C
		void f_H14() { std::launder(&mp_State)->m_Items.f_Clear(); } // W at the removal
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_H15() { std::to_address(&mp_State)->m_Items.f_Clear(); } // W at the removal
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_H16() { CUnrelated *pOther = __builtin_bit_cast(CUnrelated *, &mp_State); (void)pOther; } // W [impl85 R3 section 10 (reinterpretation): a pointer's bits read as another class's pointer]
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of another class here without the authority of those phases on its own object (names rule N2)
		void f_H17() { unsigned long Address = reinterpret_cast<unsigned long>(&mp_State); auto *pBack = reinterpret_cast<CState *>(Address); (void)pBack; } // W once, at the conversion
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Items' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		// The member's address.
		void f_M01() { g_Kept = std::bit_cast<unsigned long>(&mp_Map); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_Map' is declared to lose entries only in Destroy, but a view of it is converted or written as bytes here by 'bit_cast' (names rule N1f)
		void f_M02() { g_Kept = __builtin_bit_cast(unsigned long, &mp_Map); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is converted here to an integer (names rule N1f)
		void f_M03() { g_pcKept = static_cast<void const *>(&mp_Map); } // C
		void f_M04() { unsigned long Kept = 0; memcpy(&Kept, &mp_Map, sizeof(Kept)); (void)Kept; } // C: memcpy FROM it
		void f_M05() { CMap *pMap = std::launder(&mp_Map); (void)pMap; } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'launder', whose parameter '_pValue', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_M06() { CMap *pMap = std::to_address(&mp_Map); (void)pMap; } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'to_address', whose parameter '_pValue', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_M07() { std::launder(&mp_Map)->f_Clear(); } // W at the removal
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'launder', whose parameter '_pValue', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		void f_M08() { CUnrelated const *pOther = reinterpret_cast<CUnrelated const *>(&mp_Map); (void)pOther; } // C
		void f_M09() { auto &Other = reinterpret_cast<CUnrelated const &>(mp_Map); (void)Other; } // C
		void f_M10() { CMap *pMap = &mp_Map; g_Kept = std::bit_cast<unsigned long>(pMap); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_Map' is declared to lose entries only in Destroy, but a view of it is converted or written as bytes here by 'bit_cast' (names rule N1f)
		void f_M11() { CMap const *pMap = &mp_Map; g_Kept = std::bit_cast<unsigned long>(pMap); } // W: to an integer (also of a pointer to const)
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'mp_Map' is declared to lose entries only in Destroy, but a view of it is converted or written as bytes here by 'bit_cast' (names rule N1f)
		DMibActorPhase(Destroy) void f_P01() { g_Kept = reinterpret_cast<unsigned long>(&mp_Map); } // W: in its phase [switch R3 section 10]
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_Map' is declared to lose entries only in Destroy, but it is converted here to an integer (names rule N1f)
		DMibActorPhase(Destroy) void f_P02() { g_Kept = std::bit_cast<unsigned long>(this); } // C: in its phase
	};

	// (d) Named only by a pointer declared DMibActorEntryCleared, given a callable.
	struct CL
	{
		int m_V = 0;
	};
	struct CInternal : NMib::NConcurrency::CActorInternal
	{
		CInternal() = default;
		CInternal(CInternal const &) = delete;
		CInternal &operator=(CInternal const &) = delete;
		TCLinkedList<CL> m_List;
		DMibActorEntryCleared(m_List) CL *m_pList = nullptr;
	};
	struct CHolderApp : NMib::NConcurrency::CActor
	{
		TCUniquePointer<CInternal> mp_pInternal;
		CInternal mp_Own;
		void f_D01() { auto &I = *mp_pInternal; I.m_List.f_Sort([](CL const &_L, CL const &_R) { return _L.m_V < _R.m_V; }); } // W [impl84, the coordinator's Q2: a callable given to a function the lists don't say keeps the entries is a possible removal, whose clearing is checked]
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_List' loses an entry here, but 'm_pList', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_D02() { mp_pInternal->m_List.f_Sort([](CL const &_L, CL const &_R) { return _L.m_V < _R.m_V; }); } // W [impl84, the coordinator's Q2: a callable given to a function the lists don't say keeps the entries is a possible removal, whose clearing is checked]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_List' loses an entry here, but 'm_pList', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_D03() { mp_Own.m_List.f_Sort([](CL const &_L, CL const &_R) { return _L.m_V < _R.m_V; }); } // W [impl84, the coordinator's Q2: a callable given to a function the lists don't say keeps the entries is a possible removal, whose clearing is checked]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_List' loses an entry here, but 'm_pList', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_D04() { auto &I = *mp_pInternal; I.m_pList = nullptr; I.m_List.f_Clear(); } // C
	};
}
