// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// Where each instruction is reported (LOWERING.md §3): what it lowers; the
// use of a default argument or a default member initializer where it is
// used; the end of what it makes where the use's full expression ends (on an
// exception's way, where the exception is thrown); in a macro, where the
// macro is expanded.

struct CObject {
  CObject(int *_pValue);
  ~CObject();
  int *m_pValue;
};
int g_Value;
int *fg_Make();
int fg_Default(CObject _Object = CObject(fg_Make()));
struct CMembers {
  int *m_pValue = fg_Make();
};
#define DRead(d_pValue) (*d_pValue)

int fg_Uses() {
  CMembers Members{};
  return fg_Default() + DRead(Members.m_pValue);
}
// CHECK-LABEL: root fg_Uses function
// CHECK: default m_pValue [&Local(Members)] throws  ; @[[@LINE-4]]:20 ctx 1
// CHECK: default Temporary#1(CXXDefaultArgExpr) _Object throws  ; @[[@LINE-4]]:10 ctx 2
// CHECK: %1 = call direct fg_Default [obj Temporary#1(CXXDefaultArgExpr)] throws  ; @[[@LINE-5]]:10
// CHECK: %2 = load Local(Members).Field(m_pValue)  ; @[[@LINE-6]]:25
// CHECK: ends [Temporary#1(CXXDefaultArgExpr) CObject::~CObject]  ; @[[@LINE-7]]:3
// CHECK: ends unwinding [Local(Members), Temporary#1(CXXDefaultArgExpr) CObject::~CObject]  ; @[[@LINE-8]]:10
// The roots of the defaults, reported where they are written.
// CHECK-LABEL: root CMembers::m_pValue default-initializer
// CHECK: %1 = call direct fg_Make throws  ; @18:19
// CHECK-LABEL: root fg_Default(_Object) default-argument
// CHECK: %1 = call direct fg_Make throws  ; @16:42
