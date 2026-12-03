// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 --target=x86_64-linux-gnu -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=DUMP
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 --target=x86_64-linux-gnu -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=COUNT --implicit-check-not="an unknown of what can throw"

// Assignment 35, design (a) (the coordinator's decision on the builtin default): a builtin the lowering's table doesn't
// list is lowered as a call by its declaration, able to throw unless clang declares it nothrow; nothing about it is
// assumed. __builtin_nontemporal_store isn't declared nothrow: a call with an exceptional edge. __builtin_prefetch is
// declared nothrow: a call without one. The lowering verifier is clean.
typedef float CV4 __attribute__((vector_size(16)));
void fg_Store(CV4 *_p, CV4 _a) { __builtin_nontemporal_store(_a, _p); }
// DUMP-LABEL: root fg_Store function
// DUMP: call direct __builtin_nontemporal_store [%1, %2] throws
// DUMP-NEXT: goto -> B2 !B3
void fg_Prefetch(int *_p) { __builtin_prefetch(_p); }
// DUMP-LABEL: root fg_Prefetch function
// DUMP: call direct __builtin_prefetch [%3]{{ +}}; @
// DUMP-NEXT: goto -> B2{{$}}
// COUNT: lowering-verify-roots 2 objects 3 throwing 1
