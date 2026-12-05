// RUN: clang-tidy %s --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// A dynamic thread_local's initializer that sends a message, spliced where it is named (mal250-review-spliced-refusals.cpp).

#include "malterlib-actor-phase.h"
struct CD { int m_X = 0; };
inline CD g_D;
DMibStaticStorage CD const *g_p;
@interface CMaker
+ (int)make;
@end
// A dynamic thread_local whose initializer sends a message.
thread_local int t_Value = [CMaker make];
void f() {
  g_p = &g_D;
  int Value = t_Value;
  (void)Value;
}

// CHECK: root t_Value refused: an Objective-C expression that runs code
// CHECK: root f refused: an Objective-C expression that runs code
