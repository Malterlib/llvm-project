// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, the class rule of B sees a class template's out-of-line
// `= default` (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value; };
template <typename T>
struct THolder {
  THolder();
  THolder &operator = (THolder const &);
  THolder(THolder const &) = delete;
  THolder(THolder &&) = delete;
  THolder &operator = (THolder &&) = delete;
  DMibActorEntriesOf(mp_Entries) CEntry *mp_pEntry = nullptr;
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_pEntry' is declared to hold entries of 'mp_Entries' (DMibActorEntriesOf), but 'mp_Entries' loses entries in normal operation{{.*}}
  DMibActorEntries(Owner) NMib::NContainer::TCMap<int, CEntry> mp_Entries;
};
template <typename T>
THolder<T> &THolder<T>::operator = (THolder const &) = default; // W (not reported by 2548c50cbdb0) of THolder<int>
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'THolder<int>' declares 'mp_pEntry', a member declared to hold entries of 'mp_Entries' (DM{{.*}}
struct CHolder2 {
  CHolder2();
  CHolder2 &operator = (CHolder2 const &);
  CHolder2(CHolder2 const &) = delete;
  CHolder2(CHolder2 &&) = delete;
  CHolder2 &operator = (CHolder2 &&) = delete;
  DMibActorEntriesOf(mp_Entries) CEntry *mp_pEntry = nullptr;
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'mp_pEntry' is declared to hold entries of 'mp_Entries' (DMibActorEntriesOf), but 'mp_Entries' loses entries in normal operation{{.*}}
  DMibActorEntries(Owner) NMib::NContainer::TCMap<int, CEntry> mp_Entries;
};
CHolder2 &CHolder2::operator = (CHolder2 const &) = default; // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'CHolder2' declares 'mp_pEntry', a member declared to hold entries of 'mp_Entries' (DMibAc{{.*}}
THolder<int> g_Holder;
