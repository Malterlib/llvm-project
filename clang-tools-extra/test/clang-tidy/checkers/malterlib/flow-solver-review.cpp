// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// The first review of the solver (S1 to S15), each case with its answer under
// CONTRACTS.md §1.C: contents exactly only of cells whose address is never
// taken (EXACT), what the root stored of the others (OPEN), memory as its
// declarations say. A case may answer "not known" (a `Held` place, `unknown`),
// never a definite content that can be wrong.
#include "malterlib-concurrency.h"

using NMib::NConcurrency::TCFuture;
TCFuture<int> fg_Work();
int *fg_Maybe();
int g_A, g_B;
int *g_p;

// S1: what a parameter or memory gives may be null: the null way is taken.
struct CHolder {
  int *m_p;
  void f_Null();
};
void fg_S1Parameter(int *p) {
  if (!p) {
    "flow-point: s1-parameter-null";
// CHECK-LABEL: {{^}}point s1-parameter-null @
// CHECK-NEXT: Local(p) = {null}
// CHECK-NOT: {{^  [^ ]}}
    return;
  }
  "flow-point: s1-parameter-not-null";
// CHECK-LABEL: {{^}}point s1-parameter-not-null @
// CHECK-NEXT: Local(p) = {Local(p).Deref}
// CHECK-NOT: {{^  [^ ]}}
}
void CHolder::f_Null() {
  int *x = m_p;
  if (x == nullptr) {
    "flow-point: s1-member-null";
// CHECK-LABEL: {{^}}point s1-member-null @
// CHECK-NEXT: Local(x) = {null}
// CHECK-NOT: {{^  [^ ]}}
  }
}
struct CNode {
  CNode *m_pNext;
};
void fg_S1Loop(CNode *n) {
  while (n)
    n = n->m_pNext;
  "flow-point: s1-loop-after";
// CHECK-LABEL: {{^}}point s1-loop-after @
// CHECK-NEXT: Local(n) = {null}
// CHECK-NOT: {{^  [^ ]}}
}

// S2: a memberwise copy carries the contents; a call's result reaches what
// its arguments refer to.
struct CPointer {
  int *m_p;
};
struct CPointerPointer {
  int **m_pp;
};
int **fg_GetPointer(const CPointerPointer &);
void fg_S2Copy(int *x, int *y) {
  CPointer b;
  b.m_p = x;
  CPointer a = b;
  CPointer c;
  c.m_p = y;
  c = b;
  "flow-point: s2-copy";
// CHECK-LABEL: {{^}}point s2-copy @
// CHECK-NEXT: Local(a).Field(m_p) = {Local(x).Deref, null}
// CHECK-NEXT: Local(b).Field(m_p) = {Local(x).Deref, null}
// CHECK-NEXT: Local(c).Field(m_p) = {Local(x).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}
void fg_S2Result() {
  int *x = nullptr;
  CPointerPointer s;
  s.m_pp = &x;
  int **q = fg_GetPointer(s);
  "flow-point: s2-result";
// Given through a reference to const, s comes back as a view that can't
// change it (Assignment 16).
// CHECK-LABEL: {{^}}point s2-result @
// CHECK-NEXT: Local(q) = {Local(s) const, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_pp) open = {Local(x), unknown(any)}
// CHECK-NEXT: Local(x) open = {null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// S3: a const view of an object that holds a pointer that can change: what
// it points to is OPEN or memory (the object itself, lent by reference to const
// for the call alone, isn't taken: row 8 (f)); a lambda's by-reference captures
// are taken.
void fg_WriteThrough(const CPointerPointer &);
void fg_S3Shallow() {
  int *x = nullptr;
  CPointerPointer s;
  s.m_pp = &x;
  fg_WriteThrough(s);
  "flow-point: s3-shallow";
// CHECK-LABEL: {{^}}point s3-shallow @
// CHECK-NEXT: Local(s).Field(m_pp) = {Local(x)}
// CHECK-NEXT: Local(x) open = {null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
void fg_S3Lambda() {
  int *p = nullptr;
  int y = 0;
  auto fSet = [&p, &y] { p = &y; };
  fSet();
  "flow-point: s3-lambda";
// CHECK-LABEL: {{^}}point s3-lambda @
// CHECK-NEXT: Local(fSet).Field(p) open = {Local(p), unknown(any)}
// CHECK-NEXT: Local(fSet).Field(y) open = {Local(y), unknown(any)}
// CHECK-NEXT: Local(p) open = {null, unknown(any)}
// CHECK-NEXT: Local(y) open = {unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
struct CMutable {
  mutable int *m_p;
};
void fg_ReadMutable(const CMutable &);
void fg_S3Mutable(int *x) {
  CMutable m;
  m.m_p = x;
  fg_ReadMutable(m);
  "flow-point: s3-mutable";
// CHECK-LABEL: {{^}}point s3-mutable @
// CHECK-NOT: {{^  [^ ]}}
}

// S4: pointer arithmetic is somewhere in the array, never the same element.
void fg_S4(int **p, int *a, int *b) {
  p[0] = a;
  p[1] = b;
  int *r = p[0];
  int *Local[2] = {a, a};
  int **q = Local;
  q[1] = b;
  int *s = Local[0];
  "flow-point: s4";
// CHECK-LABEL: {{^}}point s4 @
// CHECK-NEXT: Local(Local).Elem(0) open = {Local(a).Deref, Local(b).Deref, null, unknown(any)}
// CHECK-NEXT: Local(Local).Elem(1) open = {Local(a).Deref, Local(b).Deref, null, unknown(any)}
// CHECK-NEXT: Local(q) = {Local(Local).Elem(0)}
// CHECK-NEXT: Local(r) = {Local(p).Deref.Deref, null}
// CHECK-NEXT: Local(s) = {Local(a).Deref, Local(b).Deref, null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// S5: past the target cap the value can't be told (a loaded value; a place
// register on the way is never cut, reviews/solver-5 U1).
struct CTree {
  CTree *a, *b, *c, *d, *e;
  int *v;
};
void fg_S5(CTree *root, int *x, int n) {
  CTree *t = root;
  for (int i = 0; i < n; ++i)
    t = i & 1 ? t->a : i & 2 ? t->b : i & 4 ? t->c : i & 8 ? t->d : t->e;
  t->v = x;
  int *r = root->v;
  "flow-point: s5";
// CHECK-LABEL: {{^}}point s5 @
// CHECK-NEXT: Local(i) = {uninit}
// CHECK-NEXT: Local(r) = {Local(root).Deref.Field(v).Deref, null}
// CHECK-NEXT: Local(t) = {Local(root).Deref, Local(root).Deref.Field(a).Deref, Local(root).Deref.Field(a).Deref.Field(a).Deref, Local(root).Deref.Field(a).Deref.Field(b).Deref, Local(root).Deref.Field(a).Deref.Field(c).Deref, Local(root).Deref.Field(a).Deref.Field(d).Deref, Local(root).Deref.Field(a).Deref.Field(e).Deref, Local(root).Deref.Field(b).Deref, Local(root).Deref.Field(b).Deref.Field(a).Deref, Local(root).Deref.Field(b).Deref.Field(b).Deref, Local(root).Deref.Field(b).Deref.Field(c).Deref, Local(root).Deref.Field(b).Deref.Field(d).Deref, Local(root).Deref.Field(b).Deref.Field(e).Deref, Local(root).Deref.Field(c).Deref, Local(root).Deref.Field(c).Deref.Field(a).Deref, Local(root).Deref.Field(c).Deref.Field(b).Deref, Local(root).Deref.Field(c).Deref.Field(c).Deref, Local(root).Deref.Field(c).Deref.Field(d).Deref, Local(root).Deref.Field(c).Deref.Field(e).Deref, Local(root).Deref.Field(d).Deref, Local(root).Deref.Field(d).Deref.Field(a).Deref, Local(root).Deref.Field(d).Deref.Field(b).Deref, Local(root).Deref.Field(d).Deref.Field(c).Deref, Local(root).Deref.Field(d).Deref.Field(d).Deref, Local(root).Deref.Field(d).Deref.Field(e).Deref, Local(root).Deref.Field(e).Deref, Local(root).Deref.Field(e).Deref.Field(a).Deref, Local(root).Deref.Field(e).Deref.Field(b).Deref, Local(root).Deref.Field(e).Deref.Field(c).Deref, Local(root).Deref.Field(e).Deref.Field(d).Deref, Local(root).Deref.Field(e).Deref.Field(e).Deref, null, unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
}

// S6: a step past the path limit through a pointer is somewhere it points to,
// not part of the pointer's own object.
struct CL6 {
  CPointer *m_p;
};
struct CL5 {
  CL6 a;
};
struct CL4 {
  CL5 a;
};
struct CL3 {
  CL4 a;
};
struct CL2 {
  CL3 a;
};
struct CL1 {
  CL2 a;
};
void fg_S6(CL1 &r, CPointer *other, int *x) {
  CPointer *old = r.a.a.a.a.a.m_p;
  old->m_p = x;
  r.a.a.a.a.a.m_p = other;
  int *got = old->m_p;
  CL1 l;
  l.a.a.a.a.a.m_p = other;
  CPointer *pLocal = l.a.a.a.a.a.m_p;
  "flow-point: s6";
// CHECK-LABEL: {{^}}point s6 @
// CHECK-NEXT: Local(got) = {ParamReferent(r).Field(a).Field(a).Field(a).Field(a).Field(a).Field(m_p).Any(held), null}
// CHECK-NEXT: Local(l).Field(a).Field(a).Field(a).Field(a).Field(a).Field(m_p) = {Local(other).Deref, null}
// CHECK-NEXT: Local(old) = {ParamReferent(r).Field(a).Field(a).Field(a).Field(a).Field(a).Field(m_p).Any(held), null}
// CHECK-NEXT: Local(pLocal) = {Local(other).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}

// S7: a store at an element whose index can't be told is seen from every
// element, at every depth.
void fg_S7(int i, int *y) {
  int *a[2][2] = {};
  a[i][1] = y;
  int *r = a[0][1];
  int *s = a[0][0];
  "flow-point: s7";
// CHECK-LABEL: {{^}}point s7 @
// CHECK-NEXT: Local(a).Elem(0).Elem(0) = {null}
// CHECK-NEXT: Local(a).Elem(0).Elem(1) = {Local(y).Deref, null}
// CHECK-NEXT: Local(a).Elem(1).Elem(0) = {null}
// CHECK-NEXT: Local(a).Elem(1).Elem(1) = {Local(y).Deref, null}
// CHECK-NEXT: Local(r) = {Local(y).Deref, null}
// CHECK-NEXT: Local(s) = {null}
// CHECK-NOT: {{^  [^ ]}}
}

// S8: a member function called through a base: the object is memory.
struct CPoly {
  virtual ~CPoly();
  virtual int **f_Get();
};
struct CPolyDerived : CPoly {
  int *m_p;
};
void fg_S8(int *x) {
  CPolyDerived d;
  d.m_p = x;
  CPoly &b = d;
  int **q = b.f_Get();
  *q = nullptr;
  int *r = d.m_p;
  "flow-point: s8";
// CHECK-LABEL: {{^}}point s8 @
// CHECK-NEXT: Local(q) = {Local(d).Base(CPoly), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(r) = {Local(d).Field(m_p).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}

// S9: names that may be the same object: memory, nothing remembered.
struct CDouble {
  CDouble *m_pNext, *m_pPrevious;
  int *v;
};
void fg_S9(CDouble *n, int *&a, int *&b, int *x, int *y) {
  a = x;
  b = y;
  int *r = a;
  n->v = x;
  n->m_pNext->m_pPrevious->v = y;
  int *s = n->v;
  "flow-point: s9";
// CHECK-LABEL: {{^}}point s9 @
// CHECK-NEXT: Local(r) = {ParamReferent(a).Deref, null}
// CHECK-NEXT: Local(s) = {Local(n).Deref.Field(v).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}

// S10: the end of one of several objects, of a heap object: weak, nothing.
void fg_S10(bool c, int *x) {
  CPointer a;
  a.m_p = x;
  CPointer b;
  b.m_p = x;
  CPointer *p = c ? &a : &b;
  p->~CPointer();
  CPointer *h = new CPointer{x};
  delete h;
  "flow-point: s10";
// CHECK-LABEL: {{^}}point s10 @
// CHECK-NEXT: Local(a).Field(m_p) open = {Local(x).Deref, null, unknown(any)}
// CHECK-NEXT: Local(b).Field(m_p) open = {Local(x).Deref, null, unknown(any)}
// CHECK-NEXT: Local(h) = {Heap#1(CXXNewExpr)}
// CHECK-NEXT: Local(p) = {Local(a), Local(b)}
// CHECK-NOT: {{^  [^ ]}}
}

// S11: across a suspension, memory is read again as its declarations say;
// an EXACT local keeps what it holds, stale.
TCFuture<int> fg_S11(int *&_r) {
  g_p = &g_A;
  int *pLocal = &g_B;
  co_await fg_Work();
  int *z = g_p;
  int *y = _r;
  int *w = pLocal;
  "flow-point: s11";
// CHECK-LABEL: {{^}}point s11 @
// CHECK-NEXT: Local(__promise).Field(m_pPromiseData) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}} stale
// CHECK-NEXT: Local(pLocal) = {Global(g_B)} stale
// CHECK-NEXT: Local(w) = {Global(g_B)} stale
// CHECK-NEXT: Local(y) = {ParamReferent(_r).Deref, null}
// CHECK-NEXT: Local(z) = {Global(g_p).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
  co_return 0;
}

// S12: a number made of a pointer carries its targets.
void fg_S12(int *y) {
  int *p = nullptr;
  unsigned long u = reinterpret_cast<unsigned long>(&p);
  *reinterpret_cast<int **>(u) = y;
  "flow-point: s12";
// CHECK-LABEL: {{^}}point s12 @
// CHECK-NEXT: Local(p) open = {Local(y).Deref, null, unknown(any)}
// CHECK-NEXT: Local(u) = {Local(p) const}
// CHECK-NOT: {{^  [^ ]}}
}

// S13: what a callee may have changed through a pointer is memory: a
// refinement or a reassignment of the pointer doesn't make it known.
void fg_MutPointer(int ***);
void fg_S13(int **q, int **r) {
  fg_MutPointer(&q);
  int **s = q;
  int *v1 = *s;
  if (q) {
    int *v2 = *q;
    "flow-point: s13-refined";
// CHECK-LABEL: {{^}}point s13-refined @
// CHECK-NEXT: Local(q) open = {Local(q).Deref, Local(r).Deref, null, unknown(any)}
// CHECK-NEXT: Local(s) = {Local(q).Deref, Local(r).Deref, null, unknown(any)}
// CHECK-NEXT: Local(v1) = {Local(q).Deref.Deref, Local(r).Deref.Deref, null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(v2) = {Local(q).Deref.Deref, Local(r).Deref.Deref, null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  }
  q = r;
  int *v3 = *s;
  "flow-point: s13";
// CHECK-LABEL: {{^}}point s13 @
// CHECK-NEXT: Local(q) open = {Local(q).Deref, Local(r).Deref, null, unknown(any)}
// CHECK-NEXT: Local(s) = {Local(q).Deref, Local(r).Deref, null, unknown(any)}
// CHECK-NEXT: Local(v1) = {Local(q).Deref.Deref, Local(r).Deref.Deref, null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(v2) = {uninit}
// CHECK-NEXT: Local(v3) = {Local(q).Deref.Deref, Local(r).Deref.Deref, null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
}

// S14: a result of another type than what it was given: what it was given
// been taken, so a store through the result changes nothing EXACT.
long *fg_Reinterpret(int *);
void fg_S14() {
  int x = 0;
  long *p = fg_Reinterpret(&x);
  *p = 1;
  int y = x;
  "flow-point: s14";
// CHECK-LABEL: {{^}}point s14 @
// CHECK-NEXT: Local(p) = {Local(x), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(x) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(y) = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
}

// S15: a change through a reference to a base of a base: a class with a
// base is memory.
struct CB0 {
  int *m_p;
};
struct CB1 : CB0 {};
struct CB2 : CB1 {};
void fg_MutB0(CB0 &);
void fg_S15(int *x) {
  CB2 d;
  d.m_p = x;
  fg_MutB0(d);
  int *r = d.m_p;
  "flow-point: s15";
// CHECK-LABEL: {{^}}point s15 @
// CHECK-NEXT: Local(r) = {Local(d).Field(m_p).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
}

// A may-be-alive destruction: a destructor changes nothing the solver
// remembers (an event for the rules); the cells of what ends hold `uninit`.
struct CGuard {
  ~CGuard();
  int **m_pp;
};
int fg_Read(const CGuard &);
void fg_MaybeDestroyed(bool c) {
  int *x = nullptr;
  int *y = nullptr;
  int v = c ? fg_Read(CGuard{&y}) : 0;
  "flow-point: maybe-destroyed";
// CHECK-LABEL: {{^}}point maybe-destroyed @
// CHECK-NEXT: Local(v) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(x) = {null}
// CHECK-NEXT: Local(y) open = {null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
