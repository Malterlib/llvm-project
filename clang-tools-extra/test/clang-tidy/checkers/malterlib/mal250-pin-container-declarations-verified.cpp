// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// What a container's member function is declared to keep is verified by composition (R53): declared to keep, add or give, it
// must not call a removing function on the container or its own storage, nor end or replace an element. Only a function
// declared DMibUnverified is exempt.
#include "malterlib-actor-phase.h"
using CMap = NMib::NContainer::TCMap<int, int>;
template <typename t_CData> struct DMibEntryContainer(t_CData) TCRing
{
	DMibRemovesEntries void f_Clear();
	DMibRemovesEntries void f_Remove(t_CData *_p);
	DMibKeepsEntries void f_Sort();
	DMibGivesEntry t_CData *f_First() { return &m_Data[0]; } // C [5.4.7]
	DMibKeepsEntries void f_11() { f_Sort(); (void)f_First(); (void)m_Storage.f_FindEqual(1); } // C [5.4.7]
	DMibKeepsEntries DMibUnverified void f_12() { f_Clear(); } // C [5.4.7] unverified
	DMibRemovesEntries void f_13() { f_Clear(); m_Data[0] = t_CData(); } // C [5.4.7] declared to remove
	t_CData m_Data[4];
	NMib::NContainer::TCMap<int, int> m_Storage;
};
struct CE { ~CE(); int m_V = 0; };
template struct TCRing<CE>;
