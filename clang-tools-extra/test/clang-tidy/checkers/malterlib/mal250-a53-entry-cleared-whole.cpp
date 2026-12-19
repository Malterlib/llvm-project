// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibActorEntryCleared: the object that holds both the member and the
// pointer declared cleared with its entries, ended as a whole (a destructor
// call, also Malterlib's fg_DeleteObject reached from an owning pointer's
// destructor or reset, `std::destroy_at`, an owning pointer cleared or
// assigned), ends the pointer with the entries: no removal. The member ended
// or replaced while the pointer stays (destroyed alone, moved out, the holder
// assigned) is one. A pointer can't be declared of a member of another object
// (the pointer in the actor, the map in its pimpl struct): a misuse, reported
// at the declaration. Lines marked C must stay clean, W reported, M are
// misuses reported at the declaration.

#include "malterlib-actor-phase.h"

namespace std
{
	template <typename t_CType>
	void destroy_at(t_CType *_pObject)
	{
		_pObject->~t_CType();
	}
}

namespace NHolder
{
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue *f_FindEqual(t_CKey const &_Key) { return fg_ModelResult<t_CValue *>(*this); }
		bool f_Remove(t_CKey const &_Key);
		void f_Remove(t_CValue *_pValue);
		void f_Clear();
	};

	struct CEntry
	{
		int m_V = 0;
	};

	// As Malterlib's fg_DeleteObject: the object destroyed through its destructor.
	template <typename tf_CObjectType>
	void fg_DeleteObject(tf_CObjectType *_pObject)
	{
		_pObject->~tf_CObjectType();
	}

	template <typename t_CType>
	struct TCUniquePointer
	{
		TCUniquePointer() = default;
		~TCUniquePointer()
		{
			if (mp_pObject)
				fg_DeleteObject(mp_pObject);
		}
		t_CType *operator -> () const { return mp_pObject; }
		t_CType &operator * () const { return *mp_pObject; }
		void f_Clear()
		{
			if (mp_pObject)
				fg_DeleteObject(mp_pObject);
			mp_pObject = nullptr;
		}
		t_CType *mp_pObject = nullptr;
	};

	struct CTrust : CActor
	{
		// Copyable and movable here (the model CActorInternal is, the real one isn't), which the cases below use: the
		// class rule reports it (Assignment 55 item 4).
		struct CInternal : NMib::NConcurrency::CActorInternal
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'CInternal' declares 'm_pPrimaryListen', a member declared to hold entries of 'm_Listen' (DMibActorEntryCleared), but its copy constructor has no body of its own{{.*}}
		{
			TCMap<CStr, CEntry> m_Listen;
			DMibActorEntryCleared(m_Listen) CEntry *m_pPrimaryListen = nullptr;
		};
		TCUniquePointer<CInternal> mp_pInternal;
		NMib::NStorage::TCSharedPointer<CInternal> mp_pShared;
		CInternal *mp_pRaw = nullptr;
		CInternal mp_ByValue;

		void f_Reset() // C
		{
			mp_pInternal.f_Clear();
		}
		void f_DestroyThrough() // C
		{
			mp_pInternal->~CInternal();
		}
		void f_DestroyAt() // C
		{
			std::destroy_at(mp_pRaw);
		}
		void f_Delete() // C
		{
			delete mp_pRaw;
		}
		void f_SharedClear() // C
		{
			mp_pShared.f_Clear();
		}
		void f_SharedAssign() // C
		{
			mp_pShared = NMib::NStorage::TCSharedPointer<CInternal>();
		}
		void f_ByValueDestroy() // C
		{
			mp_ByValue.~CInternal();
		}
		void f_ByValueDestroyAt() // C
		{
			std::destroy_at(&mp_ByValue);
		}

		// The member ends or is replaced while the pointer stays: destroyed
		// alone (by its destructor, or given to `std::destroy_at`, which the
		// lists declare to end what it is given), what holds both moved out
		// (the pointer stays in the source), the holder assigned memberwise
		// (the pointer is given the source's value, not null).
		void f_MemberDestroyAt() // W
		{
			std::destroy_at(&mp_pInternal->m_Listen);
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Listen' loses an entry here, but 'm_pPrimaryListen', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
		void f_MemberDestroy() // W
		{
			mp_ByValue.m_Listen.~TCMap();
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Listen' loses an entry here, but 'm_pPrimaryListen', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
		void f_MovedOut() // W
		{
			CInternal Taken = static_cast<CInternal &&>(*mp_pInternal);
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'm_Listen' loses its entries here, its object moved out, but 'm_pPrimaryListen', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
			(void)Taken;
		}
		void f_Assigned() // W
		{
			*mp_pInternal = CInternal();
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_Listen' loses its entries here, its object assigned, but 'm_pPrimaryListen', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
		}
	};

	// The map in a pimpl struct, the pointer in the actor: can't be declared
	// (its class declares no such member), so nothing is verified.
	struct CSplit : CActor
	{
		struct CInternal : NMib::NConcurrency::CActorInternal
		{
			TCMap<CStr, CEntry> m_Listen;
		};
		TCUniquePointer<CInternal> mp_pInternal;
		DMibActorEntryCleared(m_Listen) CEntry *mp_pPrimary = nullptr; // M
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_pPrimary' is declared to be cleared with the entry of 'm_Listen{{.*}}

		void f_Reset() // C: nothing is declared
		{
			mp_pInternal.f_Clear();
		}
	};
}
