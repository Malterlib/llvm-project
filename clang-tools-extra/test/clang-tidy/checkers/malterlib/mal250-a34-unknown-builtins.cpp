// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 --target=x86_64-linux-gnu -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not="an unknown of what can throw"

// Fix list 2, item 2 (the gate runner's input, tools/remote/verify-unknown-builtins.cpp): builtins the table doesn't list
// that clang doesn't declare nothrow (the non-temporal load and store, x86's rdtscp and rdpmc; Malterlib7 reaches them
// through the compiler's intrinsic headers). Since Assignment 35 (design (a)) each is a call by its declaration, able to
// throw (an exceptional edge each: throwing 4): the lowering verifier accepts them.
// CHECK: lowering-verify-roots 4 objects 5 throwing 4
typedef float CV4 __attribute__((vector_size(16)));
void fg_Store(CV4 *_p, CV4 _a) { __builtin_nontemporal_store(_a, _p); }
CV4 fg_Load(CV4 const *_p) { return __builtin_nontemporal_load(_p); }
unsigned long long fg_Rdtscp(unsigned *_p) { return __builtin_ia32_rdtscp(_p); }
unsigned long long fg_Rdpmc(int _i) { return __builtin_ia32_rdpmc(_i); }
