// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 345, stable-members finding 1 (a false report): list E's
// verification accepts, for a declaration of the value class (round 344),
// returning the value a pointer slot part holds or what it points to, as it
// does for the iterator form (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
struct CIt { int &operator * () const; CIt &operator ++ (); bool operator != (CIt const &) const; };
int *fg_Load(DMibReturnsPart() int *const &_Slot) { return _Slot; } // C (reported by 9a278adf2dd9)
int &fg_Deref(DMibReturnsPart() int *const &_Slot) { return *_Slot; } // C (reported by 9a278adf2dd9)
int *fg_LoadThrough(DMibReturnsPart() int *const *_pSlot) { return *_pSlot; } // C (reported by 9a278adf2dd9)
int &fg_DerefThrough(DMibReturnsPart() int *const *_pSlot) { return **_pSlot; } // C (reported by 9a278adf2dd9)
CIt fg_Iterator(DMibReturnsPart() CIt const &_It) { return _It; } // C
int *fg_Mutable(DMibReturnsPart() int *&_Slot) { return _Slot; } // W a slot it can change
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'fg_Mutable' is declared to return a part of what it is given (DMibReturnsPart), but what {{.*}}
int *fg_Changed(DMibReturnsPart() int *const &_Slot, int *_pOther) { int *const &rSlot = _pOther; return rSlot; } // W not the slot
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'fg_Changed' is declared to return a part of what it is given (DMibReturnsPart), but what {{.*}}
int g_Value;
int *fg_Other(DMibReturnsPart() int *const &_Slot) { return &g_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'fg_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
