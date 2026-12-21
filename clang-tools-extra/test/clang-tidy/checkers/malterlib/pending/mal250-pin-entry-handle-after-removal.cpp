// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
		DMibActorPhase(Destroy) void fp_1() { auto It = mp_Map.f_GetIterator(); mp_Map.f_Clear(); mp_pCur = &*It; } // W [6.2.12] removed between
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
		DMibActorPhase(Destroy) void fp_2() { auto It = mp_Map.f_GetIterator(); mp_pCur = &*It; } // W [6.2.12] a function where a removal is accepted
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
		DMibActorPhase(Destroy) void fp_3() { for (auto &Entry : mp_Map) { mp_Map.f_Clear(); mp_pCur = &Entry; } } // W [6.2.12] a loop's element
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
		void f_1() { auto It = mp_Map.f_GetIterator(); fg_ForeignLibrary(*this); mp_pCur = &*It; } // W [6.2.12] the actor given to a system header's function
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
		void f_2() { for (auto &Entry : mp_Map) { fg_ForeignLibrary(*this); mp_pCur = &Entry; } } // W [6.2.12]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}mp_pCur{{.*}}
	};
}
