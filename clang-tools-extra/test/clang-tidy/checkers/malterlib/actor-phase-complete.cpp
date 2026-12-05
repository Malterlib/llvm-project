// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

#include "malterlib-actor-phase.h"

// The phase rule made complete: every way a non-const view of a collection
// declared with DMibActorEntries can come to exist is followed to its end or
// reported where it is formed. Lines marked W must warn, C must stay clean.

struct CEntry
{
	int m_Value = 0;
};

template <typename t_CType>
void fg_Keep(t_CType &_Value);

// A collection whose member functions have bodies the check reads.
template <typename t_CKey, typename t_CValue>
struct TCBodyMap
{
	struct CIterator
	{
		explicit operator bool () const;
		CIterator &operator ++ ();
		void f_Remove();
	};
	// A view holding the map by reference.
	struct CView
	{
		CView(TCBodyMap &_Map) : mp_Map(_Map) {}
		CIterator f_GetIterator() { return mp_Map.f_GetIterator(); }
		void f_Drop() { mp_Map.f_Clear(); }
		int f_Count() { return mp_Map.f_GetLen(); }

		TCBodyMap &mp_Map;
	};

	CIterator f_GetIterator();
	void f_Clear();
	int f_GetLen() const;
	t_CValue *fp_Lookup(t_CKey const &_Key) const;

	// Only a const lookup.
	t_CValue *f_Find(t_CKey const &_Key) { return fp_Lookup(_Key); }
	// Changes only a count of its own.
	void f_Touch() { ++mp_nTouched; }
	// A view of it by value.
	CView f_View() & { return *this; }
	// Itself by reference.
	TCBodyMap &f_Self() { return *this; }
	// Removes through a view it makes, which no name tells.
	void f_ClearByView() { f_View().f_Drop(); }
	// Gives itself to what has no body.
	void f_GiveAway() { fg_Keep(*this); }
	// Has no body.
	void f_Opaque();

	int mp_nTouched = 0;
};

// F1: the non-const member functions of the collection that no name list
// classifies: a view of it, itself, a function proven harmless, or reported.
struct CViews : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<CStr, CEntry> mp_Map;
	DMibActorEntries(Destroy) TCBodyMap<CStr, CEntry> mp_Body;

	void f_A14() // W
	{
		auto It = mp_Map.f_Entries().f_GetIterator();
		It.f_Remove();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
	}
	void f_A15() // W
	{
		mp_Map.f_Keys().f_GetIterator().f_Remove();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
	}
	void f_A16() // W
	{
		auto Entries = mp_Map.f_Entries();
		for (auto It = Entries.f_GetIterator(); It;)
			It.f_Remove();
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Map' is declared to lose entries only in Destroy, but is{{.*}}
	}
	void f_ViewRead() // C
	{
		for (auto It = mp_Map.f_Entries().f_GetIterator(); It; ++It)
			(void)*It;
	}
	void f_ConstView() // C
	{
		auto Entries = static_cast<TCMap<CStr, CEntry> const &>(mp_Map).f_Entries();
		(void)Entries;
	}
	void f_Find() // C
	{
		(void)mp_Body.f_Find("a");
	}
	void f_Touch() // C
	{
		mp_Body.f_Touch();
	}
	void f_ViewDrop() // W
	{
		mp_Body.f_View().f_Drop();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Body' is declared to lose entries only in Destroy, but i{{.*}}
	}
	void f_ViewCount() // C
	{
		(void)mp_Body.f_View().f_Count();
	}
	void f_Self() // W
	{
		mp_Body.f_Self().f_Clear();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Body' is declared to lose entries only in Destroy, but i{{.*}}
	}
	void f_SelfRead() // C
	{
		(void)mp_Body.f_Self().f_GetLen();
	}
	void f_ClearByView() // W
	{
		mp_Body.f_ClearByView();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Body' is declared to lose entries only in Destroy, but i{{.*}}
	}
	void f_GiveAway() // W
	{
		mp_Body.f_GiveAway();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Body' is given away here, to 'f_GiveAway', where the che{{.*}}
	}
	void f_Opaque() // W
	{
		mp_Body.f_Opaque();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Body' is given away here, to 'f_Opaque', where the check{{.*}}
	}
	DMibActorPhase(Destroy) void f_DestroyView() // C
	{
		auto It = mp_Map.f_Entries().f_GetIterator();
		It.f_Remove();
		mp_Body.f_View().f_Drop();
	}
	DMibActorPhase(Destroy) void f_DestroyOpaque() // W
	{
		mp_Body.f_Opaque();
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Body' is given away here, to 'f_Opaque', where the check{{.*}}
	}
};
