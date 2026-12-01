// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs -fblocks

// CONTRACTS.md §2.11: a block's by-copy capture made only with what is
// static is a source in the block's body, as a lambda's; made with what
// isn't, or re-pointed before the block is made, it is reported.
#include "malterlib-actor-phase.h"
struct CDescription { int m_Id = 0; };
inline constexpr CDescription gc_Description;
void fg_Need(DMibStaticStorage CDescription const *_p);
void fg_Store(void (^)());
void fg_Before() { CDescription Local; CDescription const *p = &gc_Description; p = &Local; fg_Store(^{ fg_Need(p); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_After() { CDescription Local; CDescription const *p = &gc_Description; fg_Store(^{ fg_Need(p); }); p = &Local; fg_Need(p); } // C in the block, W after
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:128: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void fg_Two(bool b) { CDescription Local; CDescription const *p = &gc_Description; if (b) p = &Local; fg_Store(^{ fg_Need(p); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:123: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
