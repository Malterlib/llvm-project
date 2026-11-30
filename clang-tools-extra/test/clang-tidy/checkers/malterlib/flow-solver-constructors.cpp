// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): a constructor's members before and after their
// initializers, a base's member after the base's, a delegating constructor;
// what has its value.
int *fg_Give();

struct CBase {
  CBase(int *_p);
  int *m_pBase;
};

// A member read before its initializer has run and after; a base's member
// after the base's initializer; a delegating constructor.
struct CMembers : CBase {
  CMembers(int *_p)
      : CBase(_p), m_pFirst(m_pSecond), m_pSecond(_p), m_pThird(m_pSecond),
        m_pFourth(m_pBase) {
    "flow-point: body";
// CHECK-LABEL: {{^}}point body @
// CHECK-NEXT: Local(_p).Deref = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: This.Base(CBase) = {Local(_p).Deref, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: This.Field(m_pFirst) = {uninit}
// CHECK-NEXT: This.Field(m_pFourth) = {Local(_p).Deref, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: This.Field(m_pSecond) = {Local(_p).Deref}
// CHECK-NEXT: This.Field(m_pThird) = {Local(_p).Deref}
// CHECK-NEXT: escaped: Local(_p).Deref
// CHECK-NEXT: has-value: This.Base(CBase) This.Field(m_pFirst) This.Field(m_pFourth) This.Field(m_pSecond) This.Field(m_pThird)
// CHECK-NOT: {{^  [^ ]}}
  }
  CMembers() : CMembers(fg_Give()) { "flow-point: delegated"; }
// CHECK-LABEL: {{^}}point delegated @
// CHECK-NEXT: This = {unknown@{{[0-9]+:[0-9]+}}, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: has-value: This
// CHECK-NOT: {{^  [^ ]}}
  int *m_pFirst;
  int *m_pSecond;
  int *m_pThird;
  int *m_pFourth;
};
CMembers g_Members(nullptr);
CMembers g_Delegated;
