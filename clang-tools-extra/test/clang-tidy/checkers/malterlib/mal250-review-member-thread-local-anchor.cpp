// RUN: clang-tidy %s --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" -- -std=c++23 2>/dev/null | FileCheck %s

// A dynamic class-static thread_local named through an object (`_S.t_Value`): its initializer is spliced at the
// access, in a context of its own whose anchor is what names the variable. The member access gave no anchor, so the
// way out of the initializer's throwing call didn't climb to the `try` around the access: it went to the unwind exit,
// and the handler was left out. Named either way, it goes to the handler now.

int fg_Make();
int fg_Fallback() noexcept;
struct S { static thread_local int t_Value; };
thread_local int S::t_Value = fg_Make();
int fg_Member(S &_S) { try { return _S.t_Value; } catch (...) { return fg_Fallback(); } }
int fg_Named() { try { return S::t_Value; } catch (...) { return fg_Fallback(); } }

// CHECK-LABEL: root fg_Member function
// CHECK: call direct fg_Make throws
// CHECK: dispatch
// CHECK: call direct fg_Fallback
// CHECK-LABEL: root fg_Named function
// CHECK: call direct fg_Make throws
// CHECK: dispatch
// CHECK: call direct fg_Fallback
