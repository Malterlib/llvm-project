// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// CONTRACTS.md §2.0.2, §5.10: a default argument is judged once, where it is
// written, also given to a reference parameter (as its address); never again
// at a call that uses it. The slot given explicitly to what can change it is
// reported at the call.
#include "malterlib-actor-phase.h"
char const *fg_Plain();
void fg_Take(DMibStaticStorage char const *_p = fg_Plain()); // W at the default
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_TakeDefault() { fg_Take(); fg_Take(); } // C reported where written
DMibStaticStorage inline char const *g_pStatic = "Static";
void fg_Reset(char const *&_rpName = g_pStatic); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given h{{.*}}
void fg_Two() { fg_Reset(); fg_Reset(); } // C
