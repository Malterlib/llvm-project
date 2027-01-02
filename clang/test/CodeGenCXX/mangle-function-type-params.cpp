// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s

// The parameters of a function type that is part of a signature can be named in
// that signature, and are then part of the mangled name. Check that the name
// does not change when a member template is instantiated in two steps, first
// with the arguments of the class and then with its own.
//
// FIXME: 'y' is the third parameter in S<int, int> and the first one in S<>, so
// it should be 'fp1_' and 'fp_' there. GCC has the same mangling, and a change
// of it is a change of the ABI.

template <typename ...Ts>
struct S {
  template <typename U>
  void result(auto (*)(Ts ..., int y) -> decltype(U() + y)) {}
};

int three(int, int, int);
int one(int);

void test() {
  // CHECK: call void @_ZN1SIJiiEE6resultIiEEvPFDTplcvT__Efp0_EiiiE(
  S<int, int>().result<int>(three);
  // CHECK: call void @_ZN1SIJEE6resultIiEEvPFDTplcvT__Efp0_EiE(
  S<>().result<int>(one);
}
