// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
	DMibKeepsEntries void f_1() { f_Clear(); } // W [5.4.7] a removing function of its own
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	DMibAddsEntry t_CData &f_2() { m_Storage.f_Clear(); return m_Data[0]; } // W [5.4.7] of its storage
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	DMibGivesEntry t_CData *f_3() { f_Remove(&m_Data[1]); return &m_Data[0]; } // W [5.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	DMibKeepsEntries void f_4() { m_Data[0].~t_CData(); } // W [5.4.7] an element ended
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	DMibKeepsEntries void f_5() { m_Data[0] = t_CData(); } // W [5.4.7] an element replaced
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	DMibGivesEntryKey int *f_6() { m_Storage.f_Remove(1); return nullptr; } // W [5.4.7]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
	t_CData m_Data[4];
	NMib::NContainer::TCMap<int, int> m_Storage;
};
struct CE { ~CE(); int m_V = 0; };
template struct TCRing<CE>;
