// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- --target=aarch64-unknown-linux-gnu -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The counters of the lowering (LOWERING.md §10): each class lowered to
// `unknown`, with where the first one is; what had to be lowered on demand
// because no CFG element evaluated it (the size of an array of variable length
// in a type the CFG doesn't look into); the roots, and those whose CFG
// couldn't be built.

int fg_Size(int _Value);

int fg_Assembly(int _Value) {
  asm volatile("" : "+r"(_Value));
  asm volatile("" : "+r"(_Value));
  return _Value;
}

unsigned long fg_TypeOfSize(int _Value) {
  return sizeof(__typeof__(char[fg_Size(_Value)]));
}

// CHECK: lowering-unknown GCCAsmStmt 2 {{.*}}flow-lowering-counts.cpp:12:3
// CHECK: lowering-ondemand CallExpr 1 {{.*}}flow-lowering-counts.cpp:18:33
// CHECK: lowering-roots 2 failed 0
