// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// The solver (SOLVER.md): the spelling pairs of flow-lowering-pairs.cpp
// give the same states.
#include "malterlib-concurrency.h"

using NMib::NConcurrency::TCFuture;
struct CValue {
  int m;
  int *operator+(int);
};
int g_Value;
int *fg_Default(int *_pValue = &g_Value);
int *fg_Read(int *);

// Each spelling pair of flow-lowering-pairs.cpp: the states agree.

// x.m, (&x)->m, (*&x).m.
void fg_Dot(CValue &x) { int *p = &x.m; "flow-point: dot"; }
// CHECK-LABEL: {{^}}point dot @
// CHECK-NEXT: Local(p) = {ParamReferent(x).Field(m)}
// CHECK-NOT: {{^  [^ ]}}
void fg_ArrowOfAddress(CValue &x) { int *p = &(&x)->m; "flow-point: arrow-of-address"; }
// CHECK-LABEL: {{^}}point arrow-of-address @
// CHECK-NEXT: Local(p) = {ParamReferent(x).Field(m)}
// CHECK-NOT: {{^  [^ ]}}
void fg_DotOfDeref(CValue &x) { int *p = &(*&x).m; "flow-point: dot-of-deref"; }
// CHECK-LABEL: {{^}}point dot-of-deref @
// CHECK-NEXT: Local(p) = {ParamReferent(x).Field(m)}
// CHECK-NOT: {{^  [^ ]}}

// A member call by its operator and by its name.
void fg_Operator(CValue &a) { int *p = a + 1; "flow-point: operator"; }
// CHECK-LABEL: {{^}}point operator @
// CHECK-NEXT: Local(p) = {ParamReferent(a), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: ParamReferent(a) = {ParamReferent(a).Deref, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
void fg_OperatorNamed(CValue &a) { int *p = a.operator+(1); "flow-point: operator-named"; }
// CHECK-LABEL: {{^}}point operator-named @
// CHECK-NEXT: Local(p) = {ParamReferent(a), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: ParamReferent(a) = {ParamReferent(a).Deref, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}

// An assignment bound to a reference and used as a value.
void fg_AssignBound(int *a, int *b) { int *&r = (a = b); int *p = r; "flow-point: assign-bound"; }
// CHECK-LABEL: {{^}}point assign-bound @
// CHECK-NEXT: Local(a) = {Local(b).Deref}
// CHECK-NEXT: Local(p) = {Local(b).Deref}
// CHECK-NEXT: Local(r) = {Local(a)}
// CHECK-NOT: {{^  [^ ]}}
void fg_AssignValue(int *a, int *b) { int *v = (a = b); int *p = v; "flow-point: assign-value"; }
// CHECK-LABEL: {{^}}point assign-value @
// CHECK-NEXT: Local(a) = {Local(b).Deref}
// CHECK-NEXT: Local(p) = {Local(b).Deref}
// CHECK-NEXT: Local(v) = {Local(b).Deref}
// CHECK-NOT: {{^  [^ ]}}

// A value, in parentheses, after a comma, in braces, in a statement
// expression, as a conditional's arms.
void fg_Plain(int *x) { int *v = x; "flow-point: plain"; }
// CHECK-LABEL: {{^}}point plain @
// CHECK-NEXT: Local(v) = {Local(x).Deref}
// CHECK-NOT: {{^  [^ ]}}
void fg_Parens(int *x) { int *v = (x); "flow-point: parens"; }
// CHECK-LABEL: {{^}}point parens @
// CHECK-NEXT: Local(v) = {Local(x).Deref}
// CHECK-NOT: {{^  [^ ]}}
void fg_Comma(int *x) { int *v = (0, x); "flow-point: comma"; }
// CHECK-LABEL: {{^}}point comma @
// CHECK-NEXT: Local(v) = {Local(x).Deref}
// CHECK-NOT: {{^  [^ ]}}
void fg_Braces(int *x) { int *v{x}; "flow-point: braces"; }
// CHECK-LABEL: {{^}}point braces @
// CHECK-NEXT: Local(v) = {Local(x).Deref}
// CHECK-NOT: {{^  [^ ]}}
void fg_Statement(int *x) { int *v = ({ x; }); "flow-point: statement"; }
// CHECK-LABEL: {{^}}point statement @
// CHECK-NEXT: Local(v) = {Local(x).Deref}
// CHECK-NOT: {{^  [^ ]}}
void fg_Conditional(bool c, int *x) { int *v = c ? x : x; "flow-point: conditional"; }
// CHECK-LABEL: {{^}}point conditional @
// CHECK-NEXT: Local(v) = {Local(x).Deref}
// CHECK-NOT: {{^  [^ ]}}

// A plain capture and an init capture of a lambda called where it is
// written.
void fg_Capture(int *x) { int *v = [x] { return x; }(); "flow-point: capture"; }
// CHECK-LABEL: {{^}}point capture @
// CHECK-NEXT: Local(v) = {Local(x).Deref}
// CHECK-NOT: {{^  [^ ]}}
void fg_InitCapture(int *x) { int *v = [x = x] { return x; }(); "flow-point: init-capture"; }
// CHECK-LABEL: {{^}}point init-capture @
// CHECK-NEXT: Local(v) = {Local(x).Deref}
// CHECK-NOT: {{^  [^ ]}}

// A default argument at two call sites.
void fg_TwoDefaults() { int *p = fg_Default(); int *q = fg_Default(); "flow-point: two-defaults"; }
// CHECK-LABEL: {{^}}point two-defaults @
// CHECK-NEXT: Global(g_Value) = {unknown@{{[0-9]+:[0-9]+}}, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(p) = {Global(g_Value), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(q) = {Global(g_Value), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
void fg_TwoWritten() { int *p = fg_Default(&g_Value); int *q = fg_Default(&g_Value); "flow-point: two-written"; }
// CHECK-LABEL: {{^}}point two-written @
// CHECK-NEXT: Global(g_Value) = {unknown@{{[0-9]+:[0-9]+}}, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(p) = {Global(g_Value), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(q) = {Global(g_Value), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}

// co_return v and co_return {v}, of a promise that takes the value.
struct CTask {
  struct promise_type {
    CTask get_return_object();
    std::suspend_never initial_suspend();
    std::suspend_never final_suspend() noexcept;
    void return_value(int *_pValue);
    void unhandled_exception();
  };
};
int *g_pLast;
CTask fg_Coreturn(int *v) { g_pLast = v; "flow-point: coreturn"; co_return v; }
// CHECK-LABEL: {{^}}point coreturn @
// CHECK-NEXT: Global(g_pLast) = {Local(v).Deref} stale
// CHECK-NEXT: Local(__promise) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(v') = {Local(v).Deref} stale
// CHECK-NEXT: Local(v) = {uninit} stale
// CHECK-NEXT: ReturnSlot = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: escaped: Local(v).Deref
// CHECK-NOT: {{^  [^ ]}}
CTask fg_CoreturnBraces(int *v) { g_pLast = v; "flow-point: coreturn-braces"; co_return {v}; }
// CHECK-LABEL: {{^}}point coreturn-braces @
// CHECK-NEXT: Global(g_pLast) = {Local(v).Deref} stale
// CHECK-NEXT: Local(__promise) = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(v') = {Local(v).Deref} stale
// CHECK-NEXT: Local(v) = {uninit} stale
// CHECK-NEXT: ReturnSlot = {unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: escaped: Local(v).Deref
// CHECK-NOT: {{^  [^ ]}}

// A call through a local function pointer and directly.
void fg_Through(int *x) { int *(*pRead)(int *) = &fg_Read; int *v = pRead(x); "flow-point: through"; }
// CHECK-LABEL: {{^}}point through @
// CHECK-NEXT: Local(pRead) = {fn fg_Read}
// CHECK-NEXT: Local(v) = {Local(x).Deref, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(x).Deref = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
void fg_Direct(int *x) { int *v = fg_Read(x); "flow-point: direct"; }
// CHECK-LABEL: {{^}}point direct @
// CHECK-NEXT: Local(v) = {Local(x).Deref, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(x).Deref = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
