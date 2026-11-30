// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// Where each instruction is reported (LOWERING.md §3): what it lowers; of a
// default argument or a default member initializer, where it is used, also
// the destruction of a temporary it makes; in a macro, where the macro is
// expanded.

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
// CHECK: %1 = call direct fg_Make throws  ; @[[@LINE-4]]:20 ctx 1
// CHECK: store init Local(Members).Field(m_pValue) [%1]  ; @[[@LINE-5]]:20
// CHECK: %2 = call direct fg_Make throws  ; @[[@LINE-5]]:10 ctx 2
// CHECK: construct Temporary#1(CXXDefaultArgExpr) CObject::CObject [%2] throws  ; @[[@LINE-6]]:10 ctx 2
// CHECK: %3 = call direct fg_Default [obj Temporary#1(CXXDefaultArgExpr)] throws  ; @[[@LINE-7]]:10
// CHECK: %4 = load Local(Members).Field(m_pValue)  ; @[[@LINE-8]]:25
// CHECK: dtor Temporary#1(CXXDefaultArgExpr) CObject::~CObject  ; @[[@LINE-9]]:10
