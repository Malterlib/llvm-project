// RUN: rm -rf %t
// RUN: split-file %s %t

// A header module.
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++20 -fmodules -emit-module -fmodule-name=pointer -x c++ %t/module.modulemap -o %t/header.pcm
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++20 -fmodules -fmodule-map-file=%t/module.modulemap -fmodule-file=%t/header.pcm -I%t -emit-llvm -o - %t/use-header.cpp | FileCheck %t/use-header.cpp

// A named module.
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++20 -emit-module-interface %t/named.cppm -o %t/named.pcm
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++20 -fmodule-file=named=%t/named.pcm -emit-llvm -o - %t/use-named.cpp | FileCheck %t/use-named.cpp

// As in PCH/builtin-constant-p-pointer.cpp: a module doesn't store the value of
// a pointer, and CodeGen evaluates the initializer again.

//--- module.modulemap
module pointer { header "header.h" export * }

//--- header.h
#pragma once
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

//--- use-header.cpp
#include "header.h"

// CHECK-DAG: @_ZZ13local_pointervE5Local = linkonce_odr constant ptr inttoptr (i64 64 to ptr), comdat, align 8
// CHECK-DAG: @Global = linkonce_odr constant %struct.S { ptr inttoptr (i64 32 to ptr), i32 1 }, comdat, align 8
// CHECK-NOT: @_ZGV
// CHECK-NOT: __cxa_guard
// CHECK-NOT: _GLOBAL__sub_I

const void *use_local() { return local_pointer(); }
const S *use_global() { return &Global; }

//--- named.cppm
export module named;

export inline const void *local_pointer() {
  static constexpr const void *Local =
      __builtin_constant_p((const void *)64LL) ? (const void *)64LL
                                               : (const void *)64LL;
  return Local;
}

//--- use-named.cpp
import named;

// CHECK: @_ZZW5named13local_pointervE5Local = linkonce_odr constant ptr inttoptr (i64 64 to ptr), comdat, align 8
// CHECK-NOT: @_ZGVZ
// CHECK-NOT: __cxa_guard

const void *use_local() { return local_pointer(); }
