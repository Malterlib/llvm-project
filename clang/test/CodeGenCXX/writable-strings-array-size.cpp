// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++20 -fwritable-strings -emit-llvm -o - %s | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-pc-windows-msvc -std=c++20 -fwritable-strings -emit-llvm -o - %s | FileCheck %s

// The instantiations of a template share the literal, but in each of them it has
// the size of the array it initializes: the larger array must not be copied from
// the global of the smaller one.

// CHECK-DAG: [[MEMBER4:@.str[.0-9]*]] = private unnamed_addr global [4 x i8] c"mem\00"
// CHECK-DAG: [[MEMBER64:@.str[.0-9]*]] = private unnamed_addr global [64 x i8] c"mem\00{{(\\00)+}}"
// CHECK-DAG: [[NEW4:@.str[.0-9]*]] = private unnamed_addr global [4 x i8] c"new\00"
// CHECK-DAG: [[NEW64:@.str[.0-9]*]] = private unnamed_addr global [64 x i8] c"new\00{{(\\00)+}}"

int value();

// CHECK: call void @llvm.memcpy{{.*}}(ptr {{[^,]*}}, ptr {{[^,]*}}[[MEMBER4]], i64 4, i1 false)
// CHECK: call void @llvm.memcpy{{.*}}(ptr {{[^,]*}}, ptr {{[^,]*}}[[MEMBER64]], i64 64, i1 false)
template <int N> struct Member {
  char a[N];
  int n;
  Member() : a("mem"), n(value()) {}
};
template struct Member<4>;
template struct Member<64>;

// CHECK: call void @llvm.memcpy{{.*}}(ptr {{[^,]*}}, ptr {{[^,]*}}[[NEW4]], i64 4, i1 false)
// CHECK: call void @llvm.memcpy{{.*}}(ptr {{[^,]*}}, ptr {{[^,]*}}[[NEW64]], i64 64, i1 false)
template <int N> struct Aggregate {
  char a[N];
  int n;
};
template <int N> Aggregate<N> *make() {
  return new Aggregate<N>{"new", value()};
}
template Aggregate<4> *make<4>();
template Aggregate<64> *make<64>();
