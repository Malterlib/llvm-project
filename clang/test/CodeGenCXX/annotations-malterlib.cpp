// No code is generated for an annotation of Malterlib, whose text starts with `malterlib-`: not at an access of a member, not for a parameter or a local, and no entry for a function or a global. Any other annotation is emitted as before, also beside one of Malterlib.
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -disable-llvm-passes -o - %s | FileCheck %s --check-prefix=NONE
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -O2 -o - %s | FileCheck %s --check-prefix=NONE
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -disable-llvm-passes -DOTHER -o - %s | FileCheck %s --check-prefix=OTHER
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -O2 -DOTHER -o - %s | FileCheck %s --check-prefix=OPTIMIZED
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -disable-llvm-passes -DBOTH -o - %s | FileCheck %s --check-prefix=BOTH
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -ast-dump %s | FileCheck %s --check-prefix=AST
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -disable-llvm-passes -o %t.annotated.ll %s
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -disable-llvm-passes -DPLAIN -o %t.plain.ll %s
// RUN: diff %t.annotated.ll %t.plain.ll

#if defined(PLAIN)
#define ANNOTATED(d_Name)
#elif defined(OTHER)
#define ANNOTATED(d_Name) [[clang::annotate("other-" d_Name)]]
#elif defined(BOTH)
#define ANNOTATED(d_Name)                                                      \
  [[clang::annotate("malterlib-" d_Name)]] [[clang::annotate("other-" d_Name)]]
#else
#define ANNOTATED(d_Name) [[clang::annotate("malterlib-" d_Name)]]
#endif

// NONE-NOT: malterlib-
// NONE-NOT: llvm.global.annotations
// NONE-NOT: llvm.ptr.annotation
// NONE-NOT: llvm.var.annotation

// OTHER-DAG: c"other-member\00", section "llvm.metadata"
// OTHER-DAG: c"other-parameter\00", section "llvm.metadata"
// OTHER-DAG: c"other-local\00", section "llvm.metadata"
// OTHER-DAG: c"other-function\00", section "llvm.metadata"
// OTHER-DAG: c"other-declared\00", section "llvm.metadata"
// OTHER-DAG: c"other-global\00", section "llvm.metadata"
// OTHER: @llvm.global.annotations = appending global [4 x { ptr, ptr, ptr, i32, ptr }]

// OPTIMIZED: @llvm.global.annotations = appending global [4 x { ptr, ptr, ptr, i32, ptr }]
// OPTIMIZED: call {{.*}}@llvm.ptr.annotation

// BOTH-NOT: malterlib-
// BOTH: @llvm.global.annotations = appending global [4 x { ptr, ptr, ptr, i32, ptr }]
// BOTH-NOT: malterlib-

struct CHolder {
  ANNOTATED("member") int *m_pValue;
  int m_Other;
  // A reference and a part of a bit field, whose accesses are other code.
  ANNOTATED("member") int &m_Reference;
  ANNOTATED("member") unsigned m_Bits : 3;
};

// AST: FieldDecl {{.*}} m_pValue 'int *'
// AST-NEXT: AnnotateAttr {{.*}} "malterlib-member"

ANNOTATED("global") int g_Value = 1;
// AST: VarDecl {{.*}} g_Value 'int' cinit
// AST: AnnotateAttr {{.*}} "malterlib-global"

ANNOTATED("declared") void fg_Declared(int *_pValue);

ANNOTATED("function") int fg_Function() { return g_Value; }

// OTHER-LABEL: define {{.*}}fg_Member
// OTHER: call ptr @llvm.ptr.annotation.p0.p0(
// BOTH-LABEL: define {{.*}}fg_Member
// BOTH: call ptr @llvm.ptr.annotation.p0.p0(
// BOTH-NOT: @llvm.ptr.annotation
// BOTH: ret
int *fg_Member(CHolder &_Holder) { return _Holder.m_pValue; }

int fg_OtherMembers(CHolder &_Holder) {
  return _Holder.m_Reference + _Holder.m_Bits;
}

// OTHER-LABEL: define {{.*}}fg_Parameter
// OTHER: call void @llvm.var.annotation.p0.p0(
// BOTH-LABEL: define {{.*}}fg_Parameter
// BOTH: call void @llvm.var.annotation.p0.p0(
// BOTH-NOT: @llvm.var.annotation
// BOTH: ret
void fg_Parameter(ANNOTATED("parameter") int *_pValue) {
  fg_Declared(_pValue);
}

// OTHER-LABEL: define {{.*}}fg_Local
// OTHER: call void @llvm.var.annotation.p0.p0(
// BOTH-LABEL: define {{.*}}fg_Local
// BOTH: call void @llvm.var.annotation.p0.p0(
// BOTH-NOT: @llvm.var.annotation
// BOTH: ret
void fg_Local() {
  ANNOTATED("local") int Value = 2;
  fg_Declared(&Value);
}

int fg_StaticLocal() {
  ANNOTATED("static") static int s_Value = 3;
  return ++s_Value;
}
