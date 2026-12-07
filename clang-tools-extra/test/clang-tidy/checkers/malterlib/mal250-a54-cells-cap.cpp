// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: cells}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: solve}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=SOLVE

// Assignment 54 item 1: a local object with more cells than the cap (CellCountLimit, 256; CONTRACTS.md §1.C.1) is
// memory, as one nested deeper than K. The cells of one object are a product over its array levels (elements past
// index 8 already share one cell per level), so `int *a[9][9][9][9][9][9]` would have 531,441. An object at the cap
// is still of a cell kind. The cells dump lists only objects of a cell kind.
int g_Value = 0;
int *fg_Unknown();

void fg_AtCap() {
  int *a[8][8][4] = {};
  a[1][2][3] = &g_Value;
  (void)a[1][2][3];
}
// CHECK-LABEL: cells fg_AtCap
// CHECK-NEXT: Local(a) EXACT

void fg_PastCap() {
  int *a[8][8][5] = {};
  int *p = &g_Value;
  a[1][2][3] = p;
  (void)a[1][2][3];
}
// CHECK-LABEL: cells fg_PastCap
// CHECK-NOT: Local(a)
// CHECK: Local(p) EXACT
// CHECK-NOT: Local(a)

void fg_Wide() {
  int *a[9][9][9][9][9][9] = {};
  int *p = fg_Unknown();
  a[1][2][3][4][5][6] = p;
  (void)a[1][2][3][4][5][6];
}
// CHECK-LABEL: cells fg_Wide
// CHECK-NOT: Local(a)
// CHECK: Local(p) EXACT
// CHECK-NOT: Local(a)

// A struct holding an array of structs with arrays: 9 * 9 * (81 + 1) + 9 cells; and one of the same depth below
// the cap: 2 * (8 + 1) * 2 + 1 = 37.
struct CInner {
  int *m_p[9][9];
  int *m_q;
};
struct COuter {
  CInner m_In[100][9];
  int *m_r[9];
};
struct CInnerSmall {
  int *m_p[2][9];
};
struct COuterSmall {
  CInnerSmall m_In[2];
  int *m_r;
};

void fg_Struct() {
  COuter Outer = {};
  COuterSmall Small = {};
  Outer.m_In[3][4].m_p[1][2] = &g_Value;
  Small.m_In[1].m_p[1][2] = &g_Value;
  COuter Copy = Outer;
  (void)Copy.m_In[3][4].m_p[1][2];
  (void)Small.m_In[1].m_p[1][2];
}
// CHECK-LABEL: cells fg_Struct
// CHECK-NOT: Local(Outer)
// CHECK-NOT: Local(Copy)
// CHECK: Local(Small) EXACT
// CHECK-NOT: Local(Outer)
// CHECK-NOT: Local(Copy)

// The debug counts: the objects past the cap (a of fg_PastCap and of fg_Wide, Outer and Copy), the largest.
// SOLVE: solver-object-cells max 531441 {{.*}}mal250-a54-cells-cap.cpp:31:8 large 4
// SOLVE: solver-object-cells-up-to 256 1
