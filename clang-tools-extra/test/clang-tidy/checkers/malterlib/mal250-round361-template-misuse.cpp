// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, stable-members finding 1: declaration-level misuse is decided
// on the INSTANTIATION by the same rules as on a non-template declaration,
// one set of rules run for both, and reported once at the written
// declaration (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; };
namespace NR361T { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
template <typename T>
struct TCApp : CPhaseActor
{
	DMibReturnsPart(mp_Missing) T const *f_Missing() const { return nullptr; } // W (not reported by 69332a8f6a53): names no member, in a template
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'f_Missing' is declared to return a part of its member 'mp_Missing' (DMibReturnsPart), but{{.*}}
	DMibReturnsPart() static T const *fs_NoObject(); // W (not reported by 69332a8f6a53): called on no object, in a template
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'fs_NoObject' is declared to return a part of the object it is called on (DMibReturnsPart){{.*}}
	DMibActorEntriesOf(mp_Nowhere) CEntry *f_Entry(); // W (not reported by 69332a8f6a53): names no member, the result form, in a template
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'f_Entry' is declared to give entries of 'mp_Nowhere' (DMibActorEntriesOf), but 'TCApp<int{{.*}}
	DMibReturnsPart(mp_V) T const *f_Ok() const { return &mp_V[0]; } // C
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, CEntry> mp_Pool;
	DMibSetInConstructor NR361T::TCVector<T> mp_V;
};
template struct TCApp<int>;
template struct TCApp<long>;
template <typename T> DMibReturnsPart() T const *fg_NoObject(T const &_Value); // W (not reported by 69332a8f6a53): a free function template called on no object
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'fg_NoObject' is declared to return a part of the object it is called on (DMibReturnsPart){{.*}}
inline int const *fg_UseNoObject(int const &_Value) { return fg_NoObject(_Value); }
struct CApp : CPhaseActor
{
	DMibReturnsPart(mp_Missing) int const *f_Missing() const { return nullptr; } // W control
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'f_Missing' is declared to return a part of its member 'mp_Missing' (DMibReturnsPart), but{{.*}}
	DMibReturnsPart() static int const *fs_NoObject(); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'fs_NoObject' is declared to return a part of the object it is called on (DMibReturnsPart){{.*}}
	DMibActorEntriesOf(mp_Nowhere) CEntry *f_Entry(); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'f_Entry' is declared to give entries of 'mp_Nowhere' (DMibActorEntriesOf), but 'CApp' has{{.*}}
	DMibReturnsPart(mp_V) int const *f_Ok() const { return &mp_V[0]; } // C
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, CEntry> mp_Pool;
	DMibSetInConstructor NR361T::TCVector<int> mp_V;
};
DMibReturnsPart() int const *fg_PlainNoObject(int const &_Value); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'fg_PlainNoObject' is declared to return a part of the object it is called on (DMibReturns{{.*}}
