// RUN: %clang_cc1 -std=c++2c -triple x86_64-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s --implicit-check-not=E5param

// An expansion statement in a template is expanded when the template is
// defined if its size is known. Check that the expansions use the parameters
// of the instantiated function, not declarations of their own, which would be
// emitted as globals named '_ZZ...E5param'.

struct Pair { int a, b; };

template <typename T>
int by_value(T param) {
  int sum = 0;
  template for (auto x : {1, 2}) sum += param;
  return sum;
}

// CHECK-LABEL: define {{.*}} i32 @_Z8by_valueIiEiT_(
// CHECK: %param.addr = alloca i32
// CHECK: store i32 %param, ptr %param.addr
// CHECK: load i32, ptr %param.addr
// CHECK: load i32, ptr %param.addr
// CHECK: ret i32
template int by_value(int);

template <typename T>
int by_pointer(T *param) {
  int sum = 0;
  template for (auto x : {1, 2}) sum += *param;
  return sum;
}

// CHECK-LABEL: define {{.*}} i32 @_Z10by_pointerIiEiPT_(
// CHECK: %param.addr = alloca ptr
// CHECK: store ptr %param, ptr %param.addr
// CHECK: load ptr, ptr %param.addr
// CHECK: load ptr, ptr %param.addr
// CHECK: ret i32
template int by_pointer(int *);

template <typename T>
int by_reference(const T &param) {
  int sum = 0;
  template for (auto x : {1, 2}) sum += param;
  return sum;
}

// CHECK-LABEL: define {{.*}} i32 @_Z12by_referenceIiEiRKT_(
// CHECK: %param.addr = alloca ptr
// CHECK: store ptr %param, ptr %param.addr
// CHECK: load ptr, ptr %param.addr
// CHECK: load ptr, ptr %param.addr
// CHECK: ret i32
template int by_reference(const int &);

template <typename T>
int in_list(T param, T param2) {
  int sum = 0;
  template for (auto x : {param, param2}) sum += x;
  return sum;
}

// CHECK-LABEL: define {{.*}} i32 @_Z7in_listIiEiT_S0_(
// CHECK: [[V1:%.*]] = load i32, ptr %param.addr
// CHECK: store i32 [[V1]], ptr %x
// CHECK: [[V2:%.*]] = load i32, ptr %param2.addr
// CHECK: store i32 [[V2]], ptr %x
// CHECK: ret i32
template int in_list(int, int);

template <typename T>
int destructuring(T param, Pair p) {
  int sum = 0;
  template for (auto x : p) sum += param;
  return sum;
}

// CHECK-LABEL: define {{.*}} i32 @_Z13destructuringIiEiT_4Pair(
// CHECK: load i32, ptr %param.addr
// CHECK: load i32, ptr %param.addr
// CHECK: ret i32
template int destructuring(int, Pair);

template <typename T>
int nested(T param) {
  int sum = 0;
  template for (auto x : {1, 2})
    template for (auto y : {1, 2})
      sum += param;
  return sum;
}

// CHECK-LABEL: define {{.*}} i32 @_Z6nestedIiEiT_(
// CHECK: load i32, ptr %param.addr
// CHECK: load i32, ptr %param.addr
// CHECK: load i32, ptr %param.addr
// CHECK: load i32, ptr %param.addr
// CHECK: ret i32
template int nested(int);

template <typename T>
int captured(T param) {
  int sum = 0;
  template for (auto x : {1, 2}) sum += [param] { return param; }();
  return sum;
}

// CHECK-LABEL: define {{.*}} i32 @_Z8capturedIiEiT_(
// CHECK: load i32, ptr %param.addr
// CHECK: load i32, ptr %param.addr
// CHECK: ret i32
template int captured(int);

template <typename T>
struct Member {
  T value;

  int f(const Member &param) {
    int sum = 0;
    template for (auto x : {1, 2}) sum += param.value;
    return sum;
  }

  int g(this auto param) {
    int sum = 0;
    template for (auto x : {1, 2}) sum += param.value;
    return sum;
  }
};

// CHECK-LABEL: define {{.*}} i32 @_ZN6MemberIiE1fERKS0_(
// CHECK: load ptr, ptr %param.addr
// CHECK: load ptr, ptr %param.addr
// CHECK: ret i32
template struct Member<int>;

// CHECK-LABEL: define {{.*}} i32 @_Z15explicit_object6MemberIiE(
// CHECK: call {{.*}} i32 @_ZNH6MemberIiE1gIS0_EEiT_(
int explicit_object(Member<int> m) { return m.g(); }

// CHECK-LABEL: define {{.*}} i32 @_ZNH6MemberIiE1gIS0_EEiT_(
// CHECK: %param = alloca %struct.Member
// CHECK: getelementptr inbounds nuw %struct.Member, ptr %param
// CHECK: getelementptr inbounds nuw %struct.Member, ptr %param
// CHECK: ret i32

int generic_lambda() {
  return [](auto param) {
    int sum = 0;
    template for (auto x : {1, 2}) sum += param;
    return sum;
  }(5);
}

// CHECK-LABEL: define {{.*}} i32 @"_ZZ14generic_lambdavENK3$_0clIiEEDaT_"(
// CHECK: load i32, ptr %param.addr
// CHECK: load i32, ptr %param.addr
// CHECK: ret i32

template <typename ...Ts>
struct S {
  template <typename U>
  void result(auto (*)(Ts ..., int y) -> decltype(U() + y)) {}
};

int three(int, int, int);

// The mangled names of functions whose signature names a parameter of a
// function type are the same as outside of an expansion statement; see
// mangle-function-type-params.cpp.
// This guards the names; it does not test which declaration the body refers to.
template <typename ...Ts>
inline void function_type_params(Ts ...ts) {
  template for (auto x : {1}) {
    S<Ts...>().template result<int>(three);
    [](auto u, auto (*)(Ts ..., int y) -> decltype(u + y)) {}(x, three);
  }
}

// CHECK-LABEL: define {{.*}} void @_Z20function_type_paramsIJiiEEvDpT_(
// CHECK: call void @_ZN1SIJiiEE6resultIiEEvPFDTplcvT__Efp0_EiiiE(
// CHECK: call void @_ZZ20function_type_paramsIJiiEEvDpT_ENKUlT_PFDTplfL1p_fL0p0_EiiiEE_clIiEEDaS2_S5_(
template void function_type_params(int, int);
