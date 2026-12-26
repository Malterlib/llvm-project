// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c++20 -fwritable-strings -emit-llvm -o - %s | FileCheck %s --implicit-check-not='@.str.14 ='
// RUN: %clang_cc1 -triple x86_64-pc-windows-msvc -std=c++20 -fwritable-strings -emit-llvm -o - %s | FileCheck %s --implicit-check-not='@.str.14 ='

// With -fwritable-strings equal string literals are not merged, but all uses of
// one literal, through a reference or a constexpr pointer, name one object.

// There is one global for each of the fourteen literals below, and no other.
// CHECK-DAG: [[RANGE:@.str[.0-9]*]] = private unnamed_addr global [6 x i8] c"range\00"
// CHECK-DAG: [[AUTO:@.str[.0-9]*]] = private unnamed_addr global [5 x i8] c"auto\00"
// CHECK-DAG: [[CONSTEXPR:@.str[.0-9]*]] = private unnamed_addr global [10 x i8] c"constexpr\00"
// CHECK-DAG: [[POINTER:@.str[.0-9]*]] = private unnamed_addr global [8 x i8] c"pointer\00"
// CHECK-DAG: [[NAMESPACE:@.str[.0-9]*]] = private unnamed_addr global [10 x i8] c"namespace\00"
// CHECK-DAG: [[UTF8:@.str[.0-9]*]] = private unnamed_addr global [5 x i8] c"utf8\00"
// CHECK-DAG: [[UTF16:@.str[.0-9]*]] = private unnamed_addr global [4 x i16] [i16 117, i16 49, i16 54, i16 0]
// CHECK-DAG: [[UTF32:@.str[.0-9]*]] = private unnamed_addr global [4 x i32] [i32 117, i32 51, i32 50, i32 0]
// CHECK-DAG: [[WIDE:@.str[.0-9]*]] = private unnamed_addr global [5 x [[WCHAR:i(16|32)]]] {{\[}}[[WCHAR]] 119, [[WCHAR]] 105, [[WCHAR]] 100, [[WCHAR]] 101, [[WCHAR]] 0]
// CHECK-DAG: [[BINDING:@.str[.0-9]*]] = private unnamed_addr global [3 x i8] c"sb\00"
// CHECK-DAG: [[DEFAULT:@.str[.0-9]*]] = private unnamed_addr global [8 x i8] c"default\00"
// CHECK-DAG: [[TEMPLATE:@.str[.0-9]*]] = private unnamed_addr global [9 x i8] c"template\00"
// CHECK-DAG: [[TWICE1:@.str[.0-9]*]] = private unnamed_addr global [6 x i8] c"twice\00"
// CHECK-DAG: [[TWICE2:@.str[.0-9]*]] = private unnamed_addr global [6 x i8] c"twice\00"

void use(const void *);

// CHECK-LABEL: define {{.*}}range_for
// CHECK: store ptr [[RANGE]], ptr %__range1
// CHECK: store ptr [[RANGE]], ptr %__begin1
// CHECK: store ptr getelementptr inbounds{{.*}} (i8, ptr [[RANGE]], i64 6), ptr %__end1
int range_for() {
  int n = 0;
  for (auto c : "range")
    n += (c != 0) + 1;
  return n;
}

// CHECK-LABEL: define {{.*}}auto_reference
// CHECK: store ptr [[AUTO]], ptr %r
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[AUTO]])
// CHECK: call void {{.*}}use{{.*}}(ptr noundef getelementptr inbounds{{.*}} (i8, ptr [[AUTO]], i64 1))
void auto_reference() {
  auto &&r = "auto";
  use(r);
  use(r + 1);
}

// CHECK-LABEL: define {{.*}}constexpr_reference
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[CONSTEXPR]])
// CHECK: call void {{.*}}use{{.*}}(ptr noundef getelementptr inbounds{{.*}} (i8, ptr [[CONSTEXPR]], i64 2))
void constexpr_reference() {
  static constexpr const auto &r = "constexpr";
  use(r);
  use(&r[2]);
}

// CHECK-LABEL: define {{.*}}constexpr_pointer
// CHECK: store ptr [[POINTER]], ptr %p
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[POINTER]])
// CHECK: call void {{.*}}use{{.*}}(ptr noundef getelementptr inbounds{{.*}} (i8, ptr [[POINTER]], i64 3))
void constexpr_pointer() {
  constexpr const char *p = "pointer";
  use(p);
  use(p + 3);
}

// CHECK-LABEL: define {{.*}}namespace_reference_1
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[NAMESPACE]])
// CHECK-LABEL: define {{.*}}namespace_reference_2
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[NAMESPACE]])
static constexpr const auto &NamespaceReference = "namespace";
void namespace_reference_1() { use(NamespaceReference); }
void namespace_reference_2() { use(NamespaceReference); }

// CHECK-LABEL: define {{.*}}utf8_range_for
// CHECK: store ptr [[UTF8]], ptr %__range1
// CHECK: store ptr [[UTF8]], ptr %__begin1
// CHECK: store ptr getelementptr inbounds{{.*}} (i8, ptr [[UTF8]], i64 5), ptr %__end1
void utf8_range_for() {
  for (auto &c : u8"utf8")
    use(&c);
}

// CHECK-LABEL: define {{.*}}utf16_range_for
// CHECK: store ptr [[UTF16]], ptr %__range1
// CHECK: store ptr [[UTF16]], ptr %__begin1
// CHECK: store ptr getelementptr inbounds{{.*}} (i8, ptr [[UTF16]], i64 8), ptr %__end1
void utf16_range_for() {
  for (auto &c : u"u16")
    use(&c);
}

// CHECK-LABEL: define {{.*}}utf32_range_for
// CHECK: store ptr [[UTF32]], ptr %__range1
// CHECK: store ptr [[UTF32]], ptr %__begin1
// CHECK: store ptr getelementptr inbounds{{.*}} (i8, ptr [[UTF32]], i64 16), ptr %__end1
void utf32_range_for() {
  for (auto &c : U"u32")
    use(&c);
}

// CHECK-LABEL: define {{.*}}wide_range_for
// CHECK: store ptr [[WIDE]], ptr %__range1
// CHECK: store ptr [[WIDE]], ptr %__begin1
// CHECK: store ptr getelementptr inbounds{{.*}} (i8, ptr [[WIDE]], i64 {{10|20}}), ptr %__end1
void wide_range_for() {
  for (auto &c : L"wide")
    use(&c);
}

// CHECK-LABEL: define {{.*}}structured_binding
// CHECK: store ptr [[BINDING]], ptr %0
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[BINDING]])
// CHECK: call void {{.*}}use{{.*}}(ptr noundef getelementptr inbounds{{.*}} (i8, ptr [[BINDING]], i64 1))
void structured_binding() {
  auto &[a, b, c] = "sb";
  use(&a);
  use(&b);
}

// CHECK-LABEL: define {{.*}}default_argument
// CHECK: call void {{.*}}take{{.*}}(ptr noundef [[DEFAULT]])
// CHECK: call void {{.*}}take{{.*}}(ptr noundef [[DEFAULT]])
void take(const char *p = "default");
void default_argument() {
  take();
  take();
}

// CHECK-LABEL: define {{.*}}in_template
// CHECK: store ptr [[TEMPLATE]], ptr %r
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[TEMPLATE]])
// CHECK-LABEL: define {{.*}}in_template
// CHECK: store ptr [[TEMPLATE]], ptr %r
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[TEMPLATE]])
template <class T> void in_template() {
  auto &&r = "template";
  use(r);
}
template void in_template<int>();
template void in_template<long>();

// A literal that is written twice is still two objects.
// CHECK-LABEL: define {{.*}}written_twice
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[TWICE1]])
// CHECK: call void {{.*}}use{{.*}}(ptr noundef [[TWICE2]])
void written_twice() {
  use("twice");
  use("twice");
}
