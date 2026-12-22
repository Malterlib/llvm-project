// RUN: %check_clang_tidy -std=c++20 -check-suffixes=BEFORE %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=FROM %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A temporary in the initializer of a range-based `for`'s range that the range isn't bound to ends before the loop up to C++20, and
// with the loop from C++23 on (2.2.5, R184).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
struct CIt { CD const *m_p; CD const &operator * () const; CIt &operator ++ (); bool operator != (CIt const &) const; };
struct CItems { CItems(); CItems(CItems const &); ~CItems(); DMibReturnsPart() CIt begin() const; DMibReturnsPart() CIt end() const; DMibReturnsPart() CItems const &f_Self() const; CD *m_pData; };
CItems fg_MkItems(); void fg_Use(CD const &);
void a01() { for (auto const &D : fg_MkItems()) fg_Use(D); } // C
void a02() { for (auto const &D : fg_MkItems().f_Self()) fg_Use(D); } // W before C++23
// CHECK-MESSAGES-BEFORE: :[[@LINE-1]]:35: warning: a temporary made in this function ends with its full expression, but a view of it is kept here as the range of the loop, which reads it after that (only from C++23 on{{.*}}
inline CD const *g_pD;
void a03() { for (auto const &D : fg_MkItems().f_Self()) g_pD = &D; } // W an element, stored
// CHECK-MESSAGES-BEFORE: :[[@LINE-1]]:35: warning: a temporary made in this function ends with its full expression, but a view of it is kept here as the range of the loop{{.*}}
// CHECK-MESSAGES-BEFORE: :[[@LINE-2]]:65: warning: '__begin1' ends with its scope{{.*}}
// CHECK-MESSAGES-BEFORE: :[[@LINE-3]]:65: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored{{.*}}
// CHECK-MESSAGES-FROM: :[[@LINE-4]]:65: warning: '__begin1' ends with its scope{{.*}}
// CHECK-MESSAGES-FROM: :[[@LINE-5]]:65: warning: the temporary that a loop goes over ends with the loop, but a view of it is kept here (stored{{.*}}
