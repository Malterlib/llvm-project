// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// `T()` and `T{}` of a pointer type are null.
#include "malterlib-actor-phase.h"
using P = int const *;
void fg_Need(DMibStaticStorage int const *_p);
void f1() { fg_Need(P()); fg_Need(P{}); int const *q{}; fg_Need(q); }
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
