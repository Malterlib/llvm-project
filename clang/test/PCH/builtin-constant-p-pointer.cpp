// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++17 -emit-pch -o %t %s
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++17 -include-pch %t -emit-llvm -o - %s | FileCheck %s

// The same without a PCH.
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++17 -include %s -emit-llvm -o - %s | FileCheck %s

// The value of a pointer isn't stored in a PCH: CodeGen evaluates the
// initializer again, without collecting notes. The integer to pointer casts are
// only constant because of the __builtin_constant_p, which must hold there too.

#ifndef HEADER_INCLUDED
#define HEADER_INCLUDED

inline const void *local_pointer() {
  static constexpr const void *Local =
      __builtin_constant_p((const void *)64LL) ? (const void *)64LL
                                               : (const void *)64LL;
  return Local;
}

struct S {
  const void *P;
  int I;
};
inline constexpr S Global = {
    __builtin_constant_p((const void *)32LL) ? (const void *)32LL : nullptr, 1};

#else

// CHECK-DAG: @_ZZ13local_pointervE5Local = linkonce_odr constant ptr inttoptr (i64 64 to ptr), comdat, align 8
// CHECK-DAG: @Global = linkonce_odr constant %struct.S { ptr inttoptr (i64 32 to ptr), i32 1 }, comdat, align 8
// CHECK-NOT: @_ZGV
// CHECK-NOT: __cxa_guard
// CHECK-NOT: _GLOBAL__sub_I

const void *use_local() { return local_pointer(); }
const S *use_global() { return &Global; }

// CHECK-LABEL: define {{.*}} @_Z13local_pointerv()
// CHECK-NOT: store
// CHECK: ret ptr

#endif
