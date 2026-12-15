// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,WALK %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: union}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ROWS %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugPhaseRows: on}}" -- -I %S/Inputs

// Assignment 62 item 2: the phase rows' hand-outs the walk reported and the rows didn't, and the conversions of an
// address of the actor, of a holder or of the member (decided: to an integer, to `void *` or another type's pointer
// that isn't to const, by a cast, `__builtin_bit_cast`, `std::bit_cast` or `dynamic_cast<void *>`: a view of the
// representation, a hand-out where formed; to a pointer to const, `const void *` included (`memcpy`'s source): a read;
// `std::launder`, `std::to_address`, `__builtin_launder`, `std::addressof` give back what they are given: followed).
// (a) A reference or pointer member's default member initializer bound to the member, also where no constructor of the
// unit runs it: given away at the initializer's expression. (d) A member named only by a pointer declared
// DMibActorEntryCleared given a callable: given away, directly and through an owner. W: reported, C: not (WALK, ROWS:
// one side only).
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
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Map' is given away here where the check can't follow it,{{.*}}
		CMap *mp_pAlias = &mp_Map; // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_Map' is given away here where the check can't follow it,{{.*}}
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
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:59: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-3]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-4]]:59: warning: 'mp_Map' has its address converted here to 'unsigned long', {{.*}}
		void f_T02() { g_Kept = std::bit_cast<unsigned long>(this); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
		void f_T03() { g_Kept = __builtin_bit_cast(unsigned long, this); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:61: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-3]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-4]]:61: warning: 'mp_Map' has its address converted here to 'unsigned long', {{.*}}
		void f_T04() { g_Kept = (unsigned long)this; } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:42: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-3]]:27: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-4]]:42: warning: 'mp_Map' has its address converted here to 'unsigned long', {{.*}}
		void f_T05() { g_pUnrelated = reinterpret_cast<CUnrelated *>(this); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:64: warning: 'm_Items' has its address converted here to 'CUnrelated *', {{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-3]]:33: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-4]]:64: warning: 'mp_Map' has its address converted here to 'CUnrelated *', t{{.*}}
		void f_T06() { g_pKept = static_cast<void *>(this); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:48: warning: 'm_Items' has its address converted here to 'void *', throug{{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-3]]:48: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-4]]:48: warning: 'mp_Map' has its address converted here to 'void *', through{{.*}}
		void f_T07() { g_pcKept = static_cast<void const *>(this); } // C
		void f_T08() { g_pUnrelated = __builtin_bit_cast(CUnrelated *, this); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:66: warning: 'm_Items' has its address converted here to 'CUnrelated *', {{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-3]]:33: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-4]]:66: warning: 'mp_Map' has its address converted here to 'CUnrelated *', t{{.*}}
		// A holder's address.
		void f_H01() { g_Kept = reinterpret_cast<unsigned long>(&mp_State); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:59: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
		void f_H02() { g_Kept = std::bit_cast<unsigned long>(&mp_State); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
		void f_H03() { g_Kept = __builtin_bit_cast(unsigned long, &mp_State); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:27: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:61: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
		void f_H04() { g_pKept = static_cast<void *>(&mp_State); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:48: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:48: warning: 'm_Items' has its address converted here to 'void *', throug{{.*}}
		void f_H05() { g_pcKept = static_cast<void const *>(&mp_State); } // C
		void f_H06() { unsigned long Kept = 0; memcpy(&Kept, &mp_State, sizeof(Kept)); (void)Kept; } // C: memcpy FROM it
		void f_H07() { memcpy(&mp_State, &g_Kept, sizeof(g_Kept)); } // W: memcpy INTO it (ROWS: also at the conversion to void *)
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
		void f_H08() { g_pKept = dynamic_cast<void *>(&mp_VirtualState); } // W (ROWS: also where the holder's address is kept, Assignment 67 A2)
// CHECK-MESSAGES-ROWS: :[[@LINE-1]]:28: warning: 'm_Items' is kept here in memory that outlives 'f_H08', thro{{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-2]]:28: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-3]]:49: warning: 'm_Items' has its address converted here to 'void *', throug{{.*}}
		void f_H09() { g_pcKept = dynamic_cast<void const *>(&mp_VirtualState); } // C
		void f_H10() { CState *pState = std::launder(&mp_State); (void)pState; } // C
		void f_H11() { CState *pState = std::to_address(&mp_State); (void)pState; } // C
		void f_H12() { CState *pState = __builtin_launder(&mp_State); (void)pState; } // C
		void f_H13() { CState *pState = std::addressof(mp_State); (void)pState; } // C
		void f_H14() { std::launder(&mp_State)->m_Items.f_Clear(); } // W at the removal
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
		void f_H15() { std::to_address(&mp_State)->m_Items.f_Clear(); } // W at the removal
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
		void f_H16() { CUnrelated *pOther = __builtin_bit_cast(CUnrelated *, &mp_State); (void)pOther; } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:39: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:72: warning: 'm_Items' has its address converted here to 'CUnrelated *', {{.*}}
		void f_H17() { unsigned long Address = reinterpret_cast<unsigned long>(&mp_State); auto *pBack = reinterpret_cast<CState *>(Address); (void)pBack; } // W once, at the conversion
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:42: warning: 'm_Items' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:74: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
		// The member's address.
		void f_M01() { g_Kept = std::bit_cast<unsigned long>(&mp_Map); } // W
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:56: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
// CHECK-MESSAGES-ROWS: :[[@LINE-2]]:56: warning: 'mp_Map' is kept here in memory that outlives 'f_M01', throu{{.*}}
		void f_M02() { g_Kept = __builtin_bit_cast(unsigned long, &mp_Map); } // W
// CHECK-MESSAGES-ROWS: :[[@LINE-1]]:61: warning: 'mp_Map' has its address converted here to 'unsigned long', {{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-2]]:61: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
		void f_M03() { g_pcKept = static_cast<void const *>(&mp_Map); } // C
		void f_M04() { unsigned long Kept = 0; memcpy(&Kept, &mp_Map, sizeof(Kept)); (void)Kept; } // C: memcpy FROM it
		void f_M05() { CMap *pMap = std::launder(&mp_Map); (void)pMap; } // C (WALK: W)
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:44: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
		void f_M06() { CMap *pMap = std::to_address(&mp_Map); (void)pMap; } // C (WALK: W)
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:47: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
		void f_M07() { std::launder(&mp_Map)->f_Clear(); } // W at the removal
// CHECK-MESSAGES-ROWS: :[[@LINE-1]]:18: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-2]]:31: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
		void f_M08() { CUnrelated const *pOther = reinterpret_cast<CUnrelated const *>(&mp_Map); (void)pOther; } // C (WALK: W)
// CHECK-MESSAGES-WALK: :[[@LINE-1]]:82: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
		void f_M09() { auto &Other = reinterpret_cast<CUnrelated const &>(mp_Map); (void)Other; } // C
		void f_M10() { CMap *pMap = &mp_Map; g_Kept = std::bit_cast<unsigned long>(pMap); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_Map' is put here in 'pMap', whose address is given to 'b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'mp_Map' is given here by non-const reference or pointer to {{.*}}
		void f_M11() { CMap const *pMap = &mp_Map; g_Kept = std::bit_cast<unsigned long>(pMap); } // W: to an integer (also of a pointer to const)
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_Map' is given here by non-const reference or pointer to {{.*}}
		DMibActorPhase(Destroy) void f_P01() { g_Kept = reinterpret_cast<unsigned long>(&mp_Map); } // C: in its phase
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
		void f_D01() { auto &I = *mp_pInternal; I.m_List.f_Sort([](CL const &_L, CL const &_R) { return _L.m_V < _R.m_V; }); } // W
// CHECK-MESSAGES-ROWS: :[[@LINE-1]]:43: warning: 'm_List' is given away here, to 'f_Sort<(the lambda at line {{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-2]]:43: warning: 'm_List' is given away here, to 'f_Sort<(lambda at {{.*}}
		void f_D02() { mp_pInternal->m_List.f_Sort([](CL const &_L, CL const &_R) { return _L.m_V < _R.m_V; }); } // W
// CHECK-MESSAGES-ROWS: :[[@LINE-1]]:18: warning: 'm_List' is given away here, to 'f_Sort<(the lambda at line {{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-2]]:18: warning: 'm_List' is given away here, to 'f_Sort<(lambda at {{.*}}
		void f_D03() { mp_Own.m_List.f_Sort([](CL const &_L, CL const &_R) { return _L.m_V < _R.m_V; }); } // W
// CHECK-MESSAGES-ROWS: :[[@LINE-1]]:18: warning: 'm_List' is given away here, to 'f_Sort<(the lambda at line {{.*}}
// CHECK-MESSAGES-WALK: :[[@LINE-2]]:18: warning: 'm_List' is given away here, to 'f_Sort<(lambda at {{.*}}
		void f_D04() { auto &I = *mp_pInternal; I.m_pList = nullptr; I.m_List.f_Clear(); } // C
	};
}
