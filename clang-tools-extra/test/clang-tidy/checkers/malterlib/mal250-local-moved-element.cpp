// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// An element moved out of the annotated collection into another container of its own kind (`ToRemove.f_Insert(fg_Move(
// Environment))`, the real DatabaseActor shape) is not a removal of the entry: the slot stays where it is, with the value
// moved from; the growth function of the receiving vector is declared to remove (it relocates its own elements), but it
// takes the element by rvalue reference, not the entry it removes. A removing function of its own kind that takes the entry
// by a changeable reference or pointer (`f_Remove(t_CData &)`) is the removal of what it is given, from whichever
// collection of the kind it is in. W: reported, C: clean.
#include "malterlib-actor-phase.h"
namespace NMoved
{
	template <typename t_CData>
	struct DMibEntryContainer(t_CData) TCVec
	{
		t_CData *begin();
		t_CData *end();
		DMibRemovesEntries t_CData &f_Insert(t_CData &&_Data);
		DMibRemovesEntries void f_Remove(t_CData &_Entry);
		DMibRemovesEntries void f_RemoveAt(int _Index);
	};
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
}
struct COld
{
	int m_V = 0;
};
struct CApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) NMoved::TCVec<COld> mp_Old;
	void f_Compact()
	{
		NMoved::TCVec<COld> ToRemove;
		for (auto &Environment : mp_Old)
			ToRemove.f_Insert(NMoved::fg_Move(Environment)); // C: the entry stays, its value is moved
	}
	void f_Take()
	{
		NMoved::TCVec<COld> ToRemove;
		for (auto &Environment : mp_Old)
			ToRemove.f_Remove(Environment); // W: a removing function of the kind, given the entry by reference
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_Old' is declared to lose entries only in Destroy, but it loses an entry to 'f_Remove', which unlinks it from the list it is in here without the authority of those phases on its own object (names rule N1a)
	}
	void f_RemoveAt() { mp_Old.f_RemoveAt(0); } // W: the collection's own removal
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'mp_Old' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_RemoveAt' here without the authority of those phases on its own object (names rule N1a)
};
