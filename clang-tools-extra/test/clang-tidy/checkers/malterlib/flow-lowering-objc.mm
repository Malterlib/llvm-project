// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -fblocks -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// Objective-C: a method definition and a block are roots (LOWERING.md §6, §8).
@interface CCounter
- (int)add:(int)_Value;
@end
int g_Value;

// An Objective-C method definition is a root; `self` is its parameter.
@implementation CCounter
- (int)add:(int)_Value {
// CHECK-LABEL: root CCounter::add: method
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: %2 = load Global(g_Value)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%1, %2]  ;{{.*}}
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  return _Value + g_Value;
}
@end

// A block is a closure that leaves: made where it is written, a member for
// each capture (by copy the value, `__block` what is captured), its body a
// root of its own.
int fg_Blocks(int _Value) {
// CHECK-LABEL: root fg_Blocks function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Value) _Value  ;{{.*}}
// CHECK-NEXT: decl Local(_Value)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init Local(Shared) [num]  ;{{.*}}
// CHECK-NEXT: decl Local(Shared)  ;{{.*}}
// CHECK-NEXT: store bind Temporary#1(BlockExpr).Field(Shared) [&Local(Shared)]  ;{{.*}}
// CHECK-NEXT: %1 = load Local(_Value)  ;{{.*}}
// CHECK-NEXT: store init Temporary#1(BlockExpr).Field(_Value) [%1]  ;{{.*}}
// CHECK-NEXT: mkclosure leaves Temporary#1(BlockExpr) <block>  ;{{.*}}
// CHECK-NEXT: decl Temporary#1(BlockExpr)  ;{{.*}}
// CHECK-NEXT: store init Local(Block) [&Temporary#1(BlockExpr)]  ;{{.*}}
// CHECK-NEXT: decl Local(Block)  ;{{.*}}
// CHECK-NEXT: ends [Temporary#1(BlockExpr)]  ;{{.*}}
// CHECK-NEXT: %2 = load Local(Block)  ;{{.*}}
// CHECK-NEXT: %3 = call indirect via %2 [num] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B3
// CHECK:  B2
// CHECK-NEXT: ret [%3]  ;{{.*}}
// CHECK-NEXT: ends [Local(Block), Local(Shared)]  ;{{.*}}
// CHECK-NEXT: goto -> B4
// CHECK:  B3
// CHECK-NEXT: ends unwinding [Local(Block), Local(Shared)]  ;{{.*}}
// CHECK-NEXT: goto -> B5
  __block int Shared = 1;
  int (^Block)(int) = ^(int _Add) { Shared += _Add; return _Value + Shared; };
// CHECK-LABEL: root <block> block
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_Add) _Add  ;{{.*}}
// CHECK-NEXT: decl Local(_Add)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_Add)  ;{{.*}}
// CHECK-NEXT: %2 = load Captured(Shared)  ;{{.*}}
// CHECK-NEXT: %3 = compute [%2, %1]  ;{{.*}}
// CHECK-NEXT: store assign Captured(Shared) [%3]  ;{{.*}}
// CHECK-NEXT: %4 = load This.Field(_Value)  ;{{.*}}
// CHECK-NEXT: %5 = load Captured(Shared)  ;{{.*}}
// CHECK-NEXT: %6 = compute [%4, %5]  ;{{.*}}
// CHECK-NEXT: ret [%6]  ;{{.*}}
// CHECK-NEXT: goto -> B2
  return Block(2);
}

