// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// An iterator, a handle or a range-based for element of a declared owner is an entry only in a function where nothing can have
// removed it: not one where a removal is accepted (a function of the phases, a constructor, the destructor), nor after the
// collection or what holds it was given to a function in a system header (N7). A plain lookup, the entry itself, has no such
// condition.
#include "malterlib-actor-phase.h"
#include "mal250-a48-foreign-library.h"
namespace NA48
{
	struct CE { int m_V = 0; };
	using CMap = NMib::NContainer::TCMap<int, CE>;
	void fg_Owned(CApp &_App);
	struct CApp : NMib::NConcurrency::CPhaseActor
	{
		DMibActorEntries(Destroy) CMap mp_Map;
		DMibActorEntriesOf(mp_Map) CE *mp_pCur = nullptr;
		void f_11() { auto It = mp_Map.f_GetIterator(); mp_pCur = &*It; } // C [6.2.12]
		void f_12() { auto It = mp_Map.f_GetIterator(); fg_ForeignRead(*this); mp_pCur = &*It; } // C [6.2.12] a const view
		void f_13() { auto It = mp_Map.f_GetIterator(); fg_Owned(*this); mp_pCur = &*It; } // C [6.2.12] a function the checks judge where its body is
		void f_14() { CE *p = mp_Map.f_FindEqual(1); fg_ForeignLibrary(*this); mp_pCur = p; } // C [6.2.12] a lookup's result, no iterator
		DMibActorPhase(Destroy) void fp_11() { mp_pCur = mp_Map.f_FindEqual(1); } // C [6.2.12]
		void f_15() { for (auto &Entry : mp_Map) mp_pCur = &Entry; } // C [6.2.2]
	};
}
