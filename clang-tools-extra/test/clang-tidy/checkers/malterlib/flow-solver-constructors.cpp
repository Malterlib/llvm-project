// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): a constructor's members before and after their
// initializers, a base's member after the base's, a delegating constructor;
// what has its value.
int *fg_Give();

struct CBase {
  CBase(int *_p);
  int *m_pBase;
};

// A member read before its initializer has run and after (the object is
// memory: what its declaration says, and `uninit` before the initializer);
// a base's member after the base's initializer; a delegating constructor.
struct CMembers : CBase {
  CMembers(int *_p)
      : CBase(_p), m_pFirst(m_pSecond), m_pSecond(_p), m_pThird(m_pSecond),
        m_pFourth(m_pBase),
        m_pFifth(({
          int *pBefore = m_pSixth;
          int *pAfter = m_pSecond;
          "flow-point: in-initializer";
// CHECK-LABEL: {{^}}point in-initializer @
// CHECK-NEXT: Local(pAfter) = {This.Field(m_pSecond).Deref, null}
// CHECK-NEXT: Local(pBefore) = {This.Field(m_pSixth).Deref, null, uninit}
// CHECK-NEXT: has-value: This.Base(CBase) This.Field(m_pFirst) This.Field(m_pFourth) This.Field(m_pSecond) This.Field(m_pThird)
// CHECK-NOT: {{^  [^ ]}}
          pAfter;
        })),
        m_pSixth(nullptr) {
    "flow-point: body";
// CHECK-LABEL: {{^}}point body @
// CHECK-NEXT: Local(pAfter) = {uninit}
// CHECK-NEXT: Local(pBefore) = {uninit}
// CHECK-NEXT: has-value: This.Base(CBase) This.Field(m_pFifth) This.Field(m_pFirst) This.Field(m_pFourth) This.Field(m_pSecond) This.Field(m_pSixth) This.Field(m_pThird)
// CHECK-NOT: {{^  [^ ]}}
  }
  CMembers() : CMembers(fg_Give()) { "flow-point: delegated"; }
// CHECK-LABEL: {{^}}point delegated @
// CHECK-NEXT: has-value: This
// CHECK-NOT: {{^  [^ ]}}
  int *m_pFirst;
  int *m_pSecond;
  int *m_pThird;
  int *m_pFourth;
  int *m_pFifth;
  int *m_pSixth;
};
CMembers g_Members(nullptr);
CMembers g_Delegated;
