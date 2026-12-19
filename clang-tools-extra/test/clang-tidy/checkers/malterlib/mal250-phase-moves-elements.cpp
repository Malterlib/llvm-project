// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rule on a DMibActorEntries collection that isn't node-stable, a declared owner of the buffer kind of
// OwnerTypes that isn't of NodeStableContainers (a vector):
// growing, shrinking, reordering or reserving moves its elements, so a pointer to one dangles as after a removal. Every
// non-const member function but element access and iteration (`operator[]`, `operator()`, a value operator,
// IteratorMethods, BuiltInElementAccessMethods: f_GetFirst, f_GetLast, f_GetArray, front, back, data, at) is a change,
// by its name and kind, whatever its body shows.

#include "malterlib-actor-phase.h"

namespace NMovesElements
{
	struct CEntry { int m_Value = 0; };

	// A declared owner of the buffer kind (OwnerTypes: TCVector=buffer).
	template <typename t_CData>
	struct TCVector
	{
		t_CData *mp_pData = nullptr;
		int mp_Len = 0;
		int mp_Capacity = 0;

		t_CData &operator [] (int _i) { return mp_pData[_i]; }
		t_CData *f_GetArray() { return mp_pData; }
		t_CData &f_GetFirst();
		t_CData *begin() { return mp_pData; }
		t_CData *end() { return mp_pData + mp_Len; }
		int f_GetLen() const { return mp_Len; }
		void f_Reserve(int _Capacity) { mp_Capacity = _Capacity; }
		int f_Grow(int _MinLen);
		void f_Sort() {}
		void f_Reverse() {}
		t_CData &f_InsertLast(t_CData const &_Data) { ++mp_Len; return mp_pData[mp_Len - 1] = _Data; }
		TCVector &operator << (t_CData const &_Data) { f_InsertLast(_Data); return *this; }
		TCVector &operator += (t_CData const &_Data) { f_InsertLast(_Data); return *this; }
	};

	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) TCVector<CEntry> mp_Vec;
		CEntry *mp_pCur = nullptr;

		void f_Normal(CEntry const &_Entry)
		{
			mp_pCur = &mp_Vec[0]; // C: element access
			mp_pCur = mp_Vec.f_GetArray(); // C
			mp_pCur = &mp_Vec.f_GetFirst(); // C
			for (CEntry &Entry : mp_Vec) // C: iteration
				Entry.m_Value = 1;
			(void)mp_Vec.f_GetLen(); // C: const
			mp_Vec.f_Reserve(8); // W: reallocates
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Vec' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Reserve' here without the authority of those phases on its own object (names rule N1a)
			mp_Vec.f_Grow(8); // W: it reallocates
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Vec' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Grow' here without the authority of those phases on its own object (names rule N1a)
			mp_Vec.f_Sort(); // W: moves elements between slots
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Vec' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Sort' here without the authority of those phases on its own object (names rule N1a)
			mp_Vec.f_Reverse(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Vec' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Reverse' here without the authority of those phases on its own object (names rule N1a)
			mp_Vec.f_InsertLast(_Entry); // W: grows
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Vec' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_InsertLast' here without the authority of those phases on its own object (names rule N1a)
			mp_Vec << _Entry; // W: an adding operator grows it
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Vec' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator<<' here without the authority of those phases on its own object (names rule N1a)
			mp_Vec += _Entry; // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Vec' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator+=' here without the authority of those phases on its own object (names rule N1a)
			auto &rVec = mp_Vec;
			rVec.f_Reserve(16); // W: through an alias
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Vec' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Reserve' here without the authority of those phases on its own object (names rule N1a)
		}

		// A collection of neither list (a user's own class) can't be declared DMibActorEntries: a misuse at the declaration,
		// crediting nothing (Assignment 56).
		struct CBag { CEntry *f_Add() { return nullptr; } void f_Reserve(int) {} };
		DMibActorEntries(Destroy) CBag mp_Bag;
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Bag' is declared DMibActorEntries, but its type, 'CBag', i{{.*}}
		void f_Bag()
		{
			mp_pCur = mp_Bag.f_Add(); // C
			mp_Bag.f_Reserve(4); // C: not judged (the misuse)
		}

		DMibActorPhase(Destroy) void f_Destroy(CEntry const &_Entry)
		{
			mp_Vec.f_Reserve(8); // C: its phase
			mp_Vec.f_InsertLast(_Entry); // C
		}
	};
}
