// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-anchors.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-casts.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-classes.cpp -- --target=aarch64-unknown-linux-gnu -std=c++2c -fenable-matrix -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-constructors.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-coroutines.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-counts.cpp -- --target=aarch64-unknown-linux-gnu -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-defaults.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-exceptions.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-lambdas.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-lifetimes.cpp -- -std=c++2c -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-order.cpp -- -std=c++2c -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-pairs.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-review2.cpp -- -std=c++2c -fblocks -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-review3.cpp -- -std=c++2c -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-review4.cpp -- -std=c++2c -Wno-vla-cxx-extension -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-review5.cpp -- -std=c++2c -Wno-vla-cxx-extension -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-review6.cpp -- -std=c++2c -Wno-vla-cxx-extension -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-statements.cpp -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %S/flow-lowering-objc.mm -- -std=c++23 -fblocks -I %S/Inputs 2>/dev/null | FileCheck %s

// The verifier of the IR (LOWERING.md §12) over the lowering's tests and the
// review inputs among them (flow-lowering-lifetimes.cpp,
// flow-lowering-review2.cpp, flow-lowering-review3.cpp,
// flow-lowering-review4.cpp, flow-lowering-review5.cpp): every instruction that
// can throw has its exceptional edge, to the handlers the statements say,
// through a landing that is one `unwound` of exactly the frame places the
// exception leaves; every object listed was made, none twice, none kept, no
// exception object at all; no way ends an object twice, "if made" or not; every
// use of a frame object, at a static place or through a register whose place is
// known, is while it is alive; every object made ends on every path, on a
// normal way by its own class's destructor when it has one; each local's end on
// a normal way is at the end of its scope; no default has two roots. Its counts
// come after the roots; a violation would be a `lowering-verify` line.

// CHECK: lowering-verify-roots
// CHECK-NOT: lowering-verify{{ |-at }}
