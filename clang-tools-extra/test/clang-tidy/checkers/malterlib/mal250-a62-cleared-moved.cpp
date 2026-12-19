// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A member moved out by a recognised move FUNCTION, `auto Taken = fg_Move(I.m_Map);`, with the
// pointer declared DMibActorEntryCleared of it cleared before or after. The removal event is the
// move's call (the instruction that binds what it gives is reached through the call's result: the address of it); a
// clearing after the removal isn't disturbed by that binding's own exceptional way (it didn't remove), as a removal's
// own isn't. Through a reference or a pointer local to the holder, the holder through an owning pointer, a raw
// pointer, or held by value. Lines marked // W must warn, // C must stay clean.

#include "malterlib-actor-phase.h"

namespace NClearedMoved
{
	template <typename t_CType>
	struct TCUniquePointer
	{
		t_CType *m_p = nullptr;
		t_CType &operator*() const;
		t_CType *operator->() const;
	};
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue *f_FindEqual(t_CKey const &_Key);
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
		TCMap();
		TCMap(TCMap &&);
		~TCMap();
	};
	// A project's own move function: listed by the options file (MoveFunctions: fg_Move) like the framework's.
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	struct CEntry
	{
		int m_Value = 0;
	};
	struct CInternal : NMib::NConcurrency::CActorInternal
	{
		CInternal() = default;
		CInternal(CInternal const &) = delete;
		CInternal &operator=(CInternal const &) = delete;
		TCMap<int, CEntry> m_Map;
		DMibActorEntryCleared(m_Map) CEntry *m_pPrimary = nullptr;
	};
	void fg_Other();
	struct CApp : NMib::NConcurrency::CActor
	{
		TCUniquePointer<CInternal> mp_pInternal;
		CInternal *mp_pRaw = nullptr;
		CInternal mp_Own;

		void f_RefBefore() { auto &I = *mp_pInternal; I.m_pPrimary = nullptr; auto Taken = fg_Move(I.m_Map); } // C
		void f_RefAfter() { auto &I = *mp_pInternal; auto Taken = fg_Move(I.m_Map); I.m_pPrimary = nullptr; } // C
		void f_RefNot() { auto &I = *mp_pInternal; auto Taken = fg_Move(I.m_Map); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_Map' loses an entry here, but 'm_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_RefCallBetween() { auto &I = *mp_pInternal; I.m_pPrimary = nullptr; fg_Other(); auto Taken = fg_Move(I.m_Map); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_Map' loses an entry here, but 'm_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_RawBefore() { auto &I = *mp_pRaw; I.m_pPrimary = nullptr; auto Taken = fg_Move(I.m_Map); } // C
		void f_PtrBefore() { auto *pI = &*mp_pInternal; pI->m_pPrimary = nullptr; auto Taken = fg_Move(pI->m_Map); } // C
		void f_PtrAfter() { auto *pI = mp_pRaw; auto Taken = fg_Move(pI->m_Map); pI->m_pPrimary = nullptr; } // C
		void f_OwnBefore() { mp_Own.m_pPrimary = nullptr; auto Taken = fg_Move(mp_Own.m_Map); } // C
		void f_OwnAfter() { auto Taken = fg_Move(mp_Own.m_Map); mp_Own.m_pPrimary = nullptr; } // C
		void f_OwnNot() { auto Taken = fg_Move(mp_Own.m_Map); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_Map' loses an entry here, but 'm_pPrimary', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		void f_CastAfter() { auto Taken = static_cast<TCMap<int, CEntry> &&>(mp_Own.m_Map); mp_Own.m_pPrimary = nullptr; } // C
		void f_RemoveBefore() { auto &I = *mp_pInternal; I.m_pPrimary = nullptr; I.m_Map.f_Remove(1); } // C
	};
}
