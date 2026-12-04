// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: points}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: cells}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --check-prefix=CELLS
// The model of CONTRACTS.md §1.C: a cell-kind frame object is EXACT only if
// its address is never taken anywhere in the root (the pass, a table over
// instruction kinds and operand positions), and then tracked like a value;
// every other one is OPEN for the whole root: what the root stores into it,
// joined, plus what can't be told; everything else is memory. Each case of
// the reviews of the solver (S: solver-1, U: solver-2) and of the model
// (N: model-1, P: model-2) with the decision the pass takes (the CELLS
// lines) and the state at its point.
int g_Static, g_Other;
thread_local int tl_Value;
void fg_Use(int *);
void fg_Keep(int **);
void fg_KeepRef(int *&);
void fg_Read(int *const &);
int fg_Condition();

// The common shapes: a local never passed by reference stays EXACT, a
// pointer from an accessor null-tested keeps its target.
struct CHolder {
  int *m_p;
  int *f_Get() const;
};
void fg_Exact(CHolder &_Holder) {
  int *p = _Holder.f_Get();
  if (!p)
    return;
  "flow-point: exact-accessor";
// CHECK-LABEL: {{^}}point exact-accessor @
// CHECK-NEXT: Local(p) = {ParamReferent(_Holder), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(p);
}
// Passed by reference anywhere: OPEN for the whole root, so nothing is
// proven through it; what was stored is still seen.
void fg_Open() {
  int *p = &g_Static;
  "flow-point: open-before";
// CHECK-LABEL: {{^}}point open-before @
// CHECK-NEXT: Local(p) open = {Global(g_Other), Global(g_Static), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
  fg_Keep(&p);
  p = &g_Other;
}
// Lent by reference to const for the call alone (row 8 (f), the old engine's
// keptBeyondCall): a callee with no body here, not declared to keep it, whose
// result can't refer to it, can't change it: it doesn't take.
void fg_ConstReference() {
  int *p = &g_Static;
  fg_Read(p);
  "flow-point: const-reference";
// CHECK-LABEL: {{^}}point const-reference @
// CHECK-NEXT: Local(p) = {Global(g_Static)}
// CHECK-NOT: {{^  [^ ]}}
}

// P1: an implicit default constructor that runs default member initializers
// with `this` (a DMI that isn't plain takes the object, C2).
struct CLink {
  int *m_p = nullptr;
  int **m_pp = &m_p;
};
void fg_P1() {
  CLink Link;
  Link.m_p = &g_Static;
  "flow-point: p1";
// CHECK-LABEL: {{^}}point p1 @
// CHECK-NEXT: Local(Link).Field(m_p) open = {Global(g_Static), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(Link).Field(m_pp) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
}
// Plain default member initializers are stores of their values: EXACT.
struct CPlain {
  int *m_p = &g_Static;
  int m_n = 1;
};
void fg_PlainDefaults() {
  CPlain Plain;
  CPlain Braces{};
  "flow-point: plain-defaults";
// CHECK-LABEL: {{^}}point plain-defaults @
// CHECK-NEXT: Local(Braces).Field(m_n) open = {unknown(any)}
// CHECK-NEXT: Local(Braces).Field(m_p) open = {Global(g_Static), unknown(any)}
// CHECK-NEXT: Local(Plain).Field(m_n) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(Plain).Field(m_p) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
}
// P2: a call's result object whose class has a DMI that isn't plain.
struct CSelf {
  int *m_p;
  CSelf *m_pSelf = this;
};
CSelf fg_MakeSelf();
void fg_P2() {
  CSelf Self = fg_MakeSelf();
  Self.m_p = &g_Static;
  "flow-point: p2";
// CHECK-LABEL: {{^}}point p2 @
// CHECK-NEXT: Local(Self).Field(m_p) open = {Global(g_Static), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(Self).Field(m_pSelf) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
}
// C3 (model-1's N9): a by-value parameter the caller may have made in place.
void fg_N9(CSelf _Self) {
  _Self.m_p = &g_Static;
  "flow-point: n9";
// CHECK-LABEL: {{^}}point n9 @
// CHECK-NEXT: Local(_Self).Field(m_p) open = {Global(g_Static), Local(_Self).Field(m_p).Deref, null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// P3: a glvalue conditional names both: a store through it joins into both
// (a place register made from names, no address taken).
void fg_P3(bool _bChoose) {
  int *a = &g_Static, *b = &g_Static;
  (_bChoose ? a : b) = &tl_Value;
  "flow-point: p3-store";
// CHECK-LABEL: {{^}}point p3-store @
// CHECK-NEXT: Local(a) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(b) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NOT: {{^  [^ ]}}
}
// ... and a reference bound to it holds both addresses: both taken.
void fg_P3Bound(bool _bChoose) {
  int *a = &g_Static, *b = &g_Static;
  int *&r = _bChoose ? a : b;
  r = &tl_Value;
  "flow-point: p3-bound";
// CHECK-LABEL: {{^}}point p3-bound @
// CHECK-NEXT: Local(a) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any)}
// CHECK-NEXT: Local(b) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any)}
// CHECK-NEXT: Local(r) = {Local(a), Local(b)}
// CHECK-NOT: {{^  [^ ]}}
}
// P9 (C4): a root that calls a function that returns twice has every cell
// OPEN.
struct CJumpBuffer {
  int m_Data[8];
};
int setjmp(CJumpBuffer &) __attribute__((returns_twice));
void fg_P9() {
  int *p = &g_Static;
  CJumpBuffer Buffer;
  if (setjmp(Buffer) != 0) {
    "flow-point: p9";
// CHECK-LABEL: {{^}}point p9 @
// CHECK-NEXT: Local(p) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
    fg_Use(p);
    return;
  }
  p = &tl_Value;
}

// N1: a callee can link two of its arguments: both taken.
void fg_Link(int ***_pppA, int **_ppB);
void fg_N1() {
  int *x = &g_Static;
  int **p = nullptr;
  fg_Link(&p, &x);
  x = &g_Static;
  "flow-point: n1";
// CHECK-LABEL: {{^}}point n1 @
// CHECK-NEXT: Local(p) open = {null, unknown(any)}
// CHECK-NEXT: Local(x) open = {Global(g_Static), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// N2: one element's address taken takes the complete object.
void fg_N2() {
  int *Arr[2] = {&g_Static, &g_Static};
  fg_Keep(&Arr[0]);
  "flow-point: n2";
// CHECK-LABEL: {{^}}point n2 @
// CHECK-NEXT: Local(Arr).Elem(0) open = {Global(g_Static), unknown(any)}
// CHECK-NEXT: Local(Arr).Elem(1) open = {Global(g_Static), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// N3: a by-value argument object that points to a local takes nothing of
// it by itself; the address went into the object (taken there).
struct CPointer {
  int **m_pp;
};
void fg_ByValue(CPointer);
void fg_N3() {
  int *x = &g_Static;
  CPointer Pointer{&x};
  fg_ByValue(Pointer);
  "flow-point: n3";
// CHECK-LABEL: {{^}}point n3 @
// CHECK-NEXT: Local(Pointer).Field(m_pp) = {Local(x)}
// CHECK-NEXT: Local(x) open = {Global(g_Static), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// N4: an integer carries the targets of the pointer it was made from.
void fg_N4() {
  int *x = &g_Static;
  long n = (long)&x;
  "flow-point: n4";
// CHECK-LABEL: {{^}}point n4 @
// CHECK-NEXT: Local(n) = {Local(x) const}
// CHECK-NEXT: Local(x) open = {Global(g_Static), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// N5 (U4): a default member initializer that lets the object go.
int **g_pp;
struct CLetsGo {
  int *a;
  int *b = (g_pp = &a, nullptr);
};
void fg_N5() {
  CLetsGo Object{};
  Object.a = &g_Static;
  "flow-point: n5";
// CHECK-LABEL: {{^}}point n5 @
// CHECK-NEXT: Local(Object).Field(a) open = {Global(g_Static), null, unknown(any)}
// CHECK-NEXT: Local(Object).Field(b) open = {null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// N6: a handle that publishes its address isn't trusted: memory.
template <class T> struct TCAutoClear {
  TCAutoClear(T *);
  ~TCAutoClear();
  T *operator->() const;
};
void fg_N6(CHolder *_pHolder) {
  TCAutoClear<CHolder> Clear(_pHolder);
  "flow-point: n6";
// CHECK-LABEL: {{^}}point n6 @
// CHECK-NOT: {{^  [^ ]}}
}
// N7: a backward jump: the pass is flow-insensitive, the object stays OPEN.
void fg_N7() {
  bool bSecond = false;
L:
  int *x = &g_Static;
  if (!bSecond) {
    g_pp = &x;
    bSecond = true;
    goto L;
  }
  "flow-point: n7";
// CHECK-LABEL: {{^}}point n7 @
// CHECK-NEXT: Local(bSecond) = {}
// CHECK-NEXT: Local(x) open = {Global(g_Static), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// N8: a call's exceptional way: an EXACT cell is what it was before the
// call (no call changes one).
void fg_Throws();
void fg_N8() {
  int *x = &g_Static;
  try {
    fg_Throws();
    x = &g_Other;
  } catch (...) {
    "flow-point: n8";
// CHECK-LABEL: {{^}}point n8 @
// CHECK-NEXT: Local(x) = {Global(g_Static)}
// CHECK-NOT: {{^  [^ ]}}
  }
}
// N10: a store through a pointer that is the OPEN cell joins into it.
void fg_N10() {
  int *x = &g_Static;
  int **pp = &x;
  *pp = &tl_Value;
  "flow-point: n10";
// CHECK-LABEL: {{^}}point n10 @
// CHECK-NEXT: Local(pp) = {Local(x)}
// CHECK-NEXT: Local(x) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// U1: a join keeps an OPEN cell OPEN.
void fg_U1(bool _bChoose) {
  int *x = &g_Static;
  if (_bChoose)
    g_pp = &x;
  "flow-point: u1";
// CHECK-LABEL: {{^}}point u1 @
// CHECK-NEXT: Local(x) open = {Global(g_Static), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// U3: a class with a `mutable` member is no cell: memory.
struct CMutable {
  mutable int *m_p;
};
void fg_U3() {
  CMutable Object{&g_Static};
  "flow-point: u3";
// CHECK-LABEL: {{^}}point u3 @
// CHECK-NOT: {{^  [^ ]}}
}
// U5: `decl` doesn't reset a cell: the initializer took it.
struct CSelfPointer {
  void *m_p;
};
void fg_U5() {
  CSelfPointer Object{&Object};
  "flow-point: u5";
// CHECK-LABEL: {{^}}point u5 @
// CHECK-NEXT: Local(Object).Field(m_p) open = {Local(Object) const, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// U6: a defaulted copy with a user-written subobject operation is no cell
// copy (the class isn't a simple aggregate).
struct CCounted {
  CCounted(const CCounted &);
  int *m_p;
};
struct COuter {
  CCounted m_Counted;
};
void fg_U6(COuter &_Source) {
  COuter Copy = _Source;
  "flow-point: u6";
// CHECK-LABEL: {{^}}point u6 @
// CHECK-NOT: {{^  [^ ]}}
}
// U8: a store through a pointer of another type takes the object.
void fg_U8() {
  int *Arr[2] = {&g_Static, &g_Static};
  *reinterpret_cast<long *>(&Arr[1]) = 0;
  "flow-point: u8";
// CHECK-LABEL: {{^}}point u8 @
// CHECK-NEXT: Local(Arr).Elem(0) open = {Global(g_Static), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(Arr).Elem(1) open = {Global(g_Static), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
}
// U9: a repeated base: no cell (a class with a base is memory).
struct CBase {
  int *m_p;
};
struct CLeft : CBase {};
struct CRight : CBase {};
struct CTwice : CLeft, CRight {};
void fg_U9() {
  CTwice Twice;
  Twice.CLeft::m_p = &g_Static;
  "flow-point: u9";
// CHECK-LABEL: {{^}}point u9 @
// CHECK-NOT: {{^  [^ ]}}
}
// U11: a union is no cell.
union UPun {
  int *m_p;
  long m_n;
};
void fg_U11() {
  UPun Pun;
  Pun.m_p = &g_Static;
  "flow-point: u11";
// CHECK-LABEL: {{^}}point u11 @
// CHECK-NOT: {{^  [^ ]}}
}
// U12: what a non-throwing `new` gives may be null.
using size_t = decltype(sizeof 0);
namespace std {
struct nothrow_t {};
extern const nothrow_t nothrow;
} // namespace std
void *operator new(size_t, const std::nothrow_t &) noexcept;
void fg_U12() {
  int *p = new (std::nothrow) int;
  if (p == nullptr) {
    "flow-point: u12-null";
// CHECK-LABEL: {{^}}point u12-null @
// CHECK-NEXT: Local(p) = {null}
// CHECK-NOT: {{^  [^ ]}}
  }
  "flow-point: u12-after";
// CHECK-LABEL: {{^}}point u12-after @
// CHECK-NEXT: Local(p) = {Heap#1(CXXNewExpr), null}
// CHECK-NOT: {{^  [^ ]}}
}
// The pair: a throwing `new` never gives null, its null way is unreachable.
void fg_U12Throwing() {
  int *p = new int;
  if (p == nullptr) {
    "flow-point: u12-throwing-null";
// CHECK-LABEL: {{^}}point u12-throwing-null: unreachable{{$}}
  }
}

// S7: a store at an element whose index can't be told joins into every
// element cell and the any-element cell; a load at a constant index reads
// its cell.
void fg_S7(int i) {
  int *Arr[2] = {&g_Static, &g_Static};
  Arr[i] = &tl_Value;
  Arr[1] = &g_Other;
  "flow-point: s7";
// CHECK-LABEL: {{^}}point s7 @
// CHECK-NEXT: Local(Arr).Elem(0) = {Global(g_Static), ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(Arr).Elem(1) = {Global(g_Other)}
// CHECK-NOT: {{^  [^ ]}}
}
// S12: a pointer made an integer takes the object it points to.
void fg_S12() {
  int *x = &g_Static;
  long n = reinterpret_cast<long>(x);
  "flow-point: s12";
// CHECK-LABEL: {{^}}point s12 @
// CHECK-NEXT: Local(n) = {Global(g_Static) const}
// CHECK-NEXT: Local(x) = {Global(g_Static)}
// CHECK-NOT: {{^  [^ ]}}
}

// The folding of local references (§1.C.4), row by row.
struct CPair {
  int *m_First;
  int *m_Second;
};
int *fg_Pointer();
int *&fg_Slot();
template <class T> T &&fg_Move(T &_Value);
void fg_Folding(int i, bool _bChoose, int **_pp, CPair *_pPair) {
  int *x = &g_Static, *y = &g_Static;
  CPair Pair{&g_Static, &g_Static};
  int *Arr[4] = {};
  auto &r1 = x;
  auto &&r2 = x;
  int *const &r3 = x;
  auto &r4 = Pair.m_First;
  auto &r5 = Arr[3];
  auto &r6 = *&x;
  auto &r7 = (fg_Condition(), x);
  auto &r8 = (x = &g_Other);
  auto &r9 = Arr[i];
  int const &r10 = 5;
  long const &r11 = i;
  int &r12 = i;
  int &r13 = r12;
  auto &r14 = _bChoose ? x : y;
  auto &r15 = *_pp;
  auto &r16 = _pPair->m_First;
  auto &r17 = fg_Slot();
  r1 = &tl_Value;
  "flow-point: folding";
// CHECK-LABEL: {{^}}point folding @
// CHECK-NEXT: Local(Arr).Elem(0) = {null}
// CHECK-NEXT: Local(Arr).Elem(1) = {null}
// CHECK-NEXT: Local(Arr).Elem(2) = {null}
// CHECK-NEXT: Local(Arr).Elem(3) = {null}
// CHECK-NEXT: Local(Pair).Field(m_First) = {Global(g_Static)}
// CHECK-NEXT: Local(Pair).Field(m_Second) = {Global(g_Static)}
// CHECK-NEXT: Local(r14) = {Local(x), Local(y)}
// CHECK-NEXT: Local(r15) = {Local(_pp).Deref, null}
// CHECK-NEXT: Local(r16) = {Local(_pPair).Deref.Field(m_First), null}
// CHECK-NEXT: Local(r17) = {unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(x) open = {Global(g_Other), Global(g_Static), ThreadLocal(tl_Value), unknown(any)}
// CHECK-NEXT: Local(y) open = {Global(g_Static), unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}

// Trusted handles (§1.C.6): the iterator of a declared owner, by its own
// operations; one that isn't trusted is memory.
template <class T> struct TCVectorIterator {
  TCVectorIterator(const TCVectorIterator &);
  TCVectorIterator &operator=(const TCVectorIterator &);
  T &operator*() const;
  T *operator->() const;
  TCVectorIterator &operator++();
  bool operator!=(const TCVectorIterator &) const;
};
template <class T> struct TCVector {
  TCVectorIterator<T> begin();
  TCVectorIterator<T> end();
};
template <class T> struct TCOtherIterator {
  TCOtherIterator(const TCOtherIterator &);
  T &operator*() const;
  TCOtherIterator &operator++();
};
template <class T> TCOtherIterator<T> fg_OtherBegin(TCVector<T> &);
void fg_Iterators(TCVector<int *> &_Vector) {
  auto It = _Vector.begin();
  ++It;
  auto Copy = It;
  int *p = *It;
  auto Other = fg_OtherBegin(_Vector);
  ++Other;
  "flow-point: iterators";
// CHECK-LABEL: {{^}}point iterators @
// CHECK-NEXT: Local(Copy) = {ParamReferent(_Vector), null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(It) = {ParamReferent(_Vector), null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(p) = {ParamReferent(_Vector).Deref, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(p);
}

// Decided while building (SOLVER.md §9): a `deref` of a register that holds
// a conditional's addresses is their place; taking a member's address of it
// takes them.
struct CRef {
  int *m_p;
};
struct CHolds {
  CRef m_Ref;
};
void fg_DerefConditional(bool _bChoose) {
  CHolds First{CRef{&g_Static}}, Second{CRef{nullptr}};
  CRef Copy = (_bChoose ? &First : &Second)->m_Ref;
  "flow-point: deref-conditional";
// CHECK-LABEL: {{^}}point deref-conditional @
// CHECK-NEXT: Local(Copy).Field(m_p) = {Global(g_Static), null, unknown(any)}
// CHECK-NEXT: Local(First).Field(m_Ref).Field(m_p) open = {Global(g_Static), unknown(any)}
// CHECK-NEXT: Local(Second).Field(m_Ref).Field(m_p) open = {null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
}
// The result of a trivial assignment is its object: its address taken
// takes it.
struct CAssigned {
  CAssigned &operator=(const CAssigned &) = default;
  int *m_p = nullptr;
};
void fg_AssignmentResult() {
  CAssigned Left, Right;
  CAssigned *p = &(Left = Right);
  "flow-point: assignment-result";
// CHECK-LABEL: {{^}}point assignment-result @
// CHECK-NEXT: Local(Left).Field(m_p) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(Right).Field(m_p) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(p) = {Local(Left)}
// CHECK-NOT: {{^  [^ ]}}
}

// The third review of the solver (solver-3), findings 2 to 9.
//
// Finding 2: a default member initializer that reads another member. The
// class has default member initializers: every object of it is OPEN from
// entry (C3), so the non-null way of `s.m_q` is reached.
struct SDmi {
  int *m_p = &g_Static;
  int *m_q = m_p;
};
void fg_F2() {
  SDmi s;
  if (s.m_q) {
    "flow-point: f2-non-null";
// CHECK-LABEL: {{^}}point f2-non-null @
// CHECK-NEXT: Local(s).Field(m_p) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_q) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  }
}
// Its pair: a simple aggregate without one, made by braces, is EXACT.
struct SPlain {
  int *m_p;
  int *m_q;
};
void fg_F2Pair() {
  SPlain s{&g_Static, &g_Other};
  if (s.m_q) {
    "flow-point: f2-pair-non-null";
// CHECK-LABEL: {{^}}point f2-pair-non-null @
// CHECK-NEXT: Local(s).Field(m_p) = {Global(g_Static)}
// CHECK-NEXT: Local(s).Field(m_q) = {Global(g_Other)}
// CHECK-NOT: {{^  [^ ]}}
  }
}

// Finding 3: a member's class has default member initializers (one takes a
// member's address): OPEN (C3, at any depth).
struct CInner3 {
  int *m_p = &g_Static;
  int **m_pp = &m_p;
};
struct COuter3 {
  CInner3 m_In;
};
void fg_F3() {
  COuter3 s;
  s.m_In.m_p = &g_Static;
  *s.m_In.m_pp = &tl_Value;
  int *q = s.m_In.m_p;
  "flow-point: f3";
// CHECK-LABEL: {{^}}point f3 @
// CHECK-NEXT: Local(q) = {Global(g_Static), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_In).Field(m_p) open = {Global(g_Static), ThreadLocal(tl_Value), unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(s).Field(m_In).Field(m_pp) open = {unknown(any), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(q);
}

// Finding 5: a class with `operator*` made in place by the caller through a
// constructor template, or with a default member initializer that
// publishes `this`. No trivial handle has a cell (Assignment 11): the first
// is no simple aggregate (a user-provided constructor), so memory; the
// second is a simple aggregate whose by-value parameter is OPEN (C3).
struct CH5 {
  template <class T> CH5(T *_p);
  int *m_p;
  long m_A, m_B;
  int &operator*() const;
};
void fg_F5(CH5 _h) {
  _h.m_p = &g_Static;
  fg_Use(nullptr);
  int *q = _h.m_p;
  "flow-point: f5";
// CHECK-LABEL: {{^}}point f5 @
// CHECK-NEXT: Local(q) = {Local(_h).Field(m_p).Deref, null}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(q);
}
struct CH5b {
  int *m_p;
  CH5b *m_pSelf = this;
  long m_A;
  int &operator*() const;
};
void fg_F5b(CH5b _h) {
  _h.m_p = &g_Static;
  fg_Use(nullptr);
  int *q = _h.m_p;
  "flow-point: f5b";
// CHECK-LABEL: {{^}}point f5b @
// CHECK-NEXT: Local(_h).Field(m_p) open = {Global(g_Static), Local(_h).Field(m_p).Deref, null, unknown(any)}
// CHECK-NEXT: Local(q) = {Global(g_Static), Local(_h).Field(m_p).Deref, null, unknown(any)}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(q);
}

// Finding 6: a copy into a member of a class with `operator*`: no trivial
// handle has a cell (Assignment 11), so it is a simple aggregate whose
// member cells the copy replaces.
struct CInner6 {
  int *m_p;
};
struct CH6 {
  CInner6 m_Inner;
  int *m_pOther;
  int &operator*() const;
};
void fg_F6(CInner6 _Src) {
  CH6 h;
  h.m_Inner.m_p = &g_Static;
  h.m_pOther = &tl_Value;
  h.m_Inner = _Src;
  int *q = h.m_pOther;
  "flow-point: f6";
// CHECK-LABEL: {{^}}point f6 @
// CHECK-NEXT: Local(h).Field(m_Inner).Field(m_p) = {Local(_Src).Field(m_p).Deref, null}
// CHECK-NEXT: Local(h).Field(m_pOther) = {ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(q) = {ThreadLocal(tl_Value)}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(q);
}

// Finding 7: an aggregate nested deeper than K (6) is memory: no place has
// two names. Its pair, nested 6 deep, is EXACT.
struct L7 {
  int *p, *q;
};
struct L6 {
  L7 a;
};
struct L5 {
  L6 a;
};
struct L4 {
  L5 a;
};
struct L3 {
  L4 a;
};
struct L2 {
  L3 a;
};
struct L1 {
  L2 a;
};
void fg_F7() {
  L1 t;
  t.a.a.a.a.a.a.q = &g_Static;
  L1 s;
  s.a.a.a.a.a.a.q = &tl_Value;
  t = s;
  int *y = t.a.a.a.a.a.a.q;
  "flow-point: f7-deep";
// CHECK-LABEL: {{^}}point f7-deep @
// CHECK-NEXT: Local(y) = {Local(t).Field(a).Field(a).Field(a).Field(a).Field(a).Field(a).Field(q).Any(held), null}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(y);
}
void fg_F7Pair() {
  L2 t;
  t.a.a.a.a.a.q = &g_Static;
  L2 s;
  s.a.a.a.a.a.q = &tl_Value;
  t = s;
  int *y = t.a.a.a.a.a.q;
  "flow-point: f7-at-k";
// CHECK-LABEL: {{^}}point f7-at-k @
// CHECK-NEXT: Local(s).Field(a).Field(a).Field(a).Field(a).Field(a).Field(q) = {ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(t).Field(a).Field(a).Field(a).Field(a).Field(a).Field(p) = {uninit}
// CHECK-NEXT: Local(t).Field(a).Field(a).Field(a).Field(a).Field(a).Field(q) = {ThreadLocal(tl_Value)}
// CHECK-NEXT: Local(y) = {ThreadLocal(tl_Value)}
// CHECK-NOT: {{^  [^ ]}}
  fg_Use(y);
}

// Finding 9: a `dynamic_cast` to a pointer may give null (`ptr dynamic`);
// its pair, a cast to a base, never does.
struct CBase9 {
  virtual ~CBase9();
};
struct CDerived9 : CBase9 {};
void fg_F9(CBase9 *_p) {
  CBase9 b;
  if (auto *pD = dynamic_cast<CDerived9 *>(&b)) {
    "flow-point: f9-cast";
// CHECK-LABEL: {{^}}point f9-cast @
// CHECK-NEXT: Local(pD) = {Local(b)}
// CHECK-NOT: {{^  [^ ]}}
  } else {
    "flow-point: f9-null";
// CHECK-LABEL: {{^}}point f9-null @
// CHECK-NEXT: Local(pD) = {null}
// CHECK-NOT: {{^  [^ ]}}
  }
}
void fg_F9Pair(CDerived9 *_p) {
  CDerived9 d;
  if (CBase9 *pB = &d) {
    "flow-point: f9-pair-base";
// CHECK-LABEL: {{^}}point f9-pair-base @
// CHECK-NEXT: Local(pB) = {Local(d).Base(CBase9)}
// CHECK-NOT: {{^  [^ ]}}
  } else {
    "flow-point: f9-pair-null";
// CHECK-LABEL: {{^}}point f9-pair-null: unreachable{{$}}
  }
}

// The weak function: its address may be null.
__attribute__((weak)) void fg_Weak();
void fg_WeakAddress() {
  void (*f)() = fg_Weak;
  if (!f) {
    "flow-point: weak-null";
// CHECK-LABEL: {{^}}point weak-null @
// CHECK-NEXT: Local(f) = {null}
// CHECK-NOT: {{^  [^ ]}}
  }
}

// Item 9 (a): the other side of a trusted handle's `!=` is read, so a
// range-based `for`'s `__end` stays EXACT, as `__begin` does.
void fg_RangeFor(TCVector<int *> &_Vector) {
  for (int *p : _Vector) {
    "flow-point: range-for";
// CHECK-LABEL: {{^}}point range-for @
// CHECK-NEXT: Local(__begin1) = {ParamReferent(_Vector), null, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(__end1) = {ParamReferent(_Vector), unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NEXT: Local(p) = {ParamReferent(_Vector).Deref, unknown@{{[0-9]+:[0-9]+}}}
// CHECK-NOT: {{^  [^ ]}}
    fg_Use(p);
  }
}

// The pass: of each root, each cell-kind frame object EXACT or OPEN and what took it.
// CELLS-LABEL: {{^}}cells fg_Exact{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_Open{{$}}
// CELLS-NEXT: {{^}}  Local(p) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_ConstReference{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-LABEL: {{^}}cells CLink::CLink{{$}}
// CELLS-LABEL: {{^}}cells fg_P1{{$}}
// CELLS-NEXT: {{^}}  Local(Link) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-LABEL: {{^}}cells CPlain::CPlain{{$}}
// CELLS-LABEL: {{^}}cells fg_PlainDefaults{{$}}
// CELLS-NEXT: {{^}}  Local(Plain) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-NEXT: {{^}}  Local(Braces) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-LABEL: {{^}}cells fg_P2{{$}}
// CELLS-NEXT: {{^}}  Local(Self) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-LABEL: {{^}}cells fg_N9{{$}}
// CELLS-NEXT: {{^}}  Local(_Self) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-LABEL: {{^}}cells fg_P3{{$}}
// CELLS-NEXT: {{^}}  Local(_bChoose) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(a) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(b) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_P3Bound{{$}}
// CELLS-NEXT: {{^}}  Local(_bChoose) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(a) OPEN by 6 addr: addr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(b) OPEN by 6 addr: addr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(r) EXACT{{$}}
// CELLS-LABEL: {{^}}cells CJumpBuffer::CJumpBuffer{{$}}
// CELLS-LABEL: {{^}}cells fg_P9{{$}}
// CELLS-NEXT: {{^}}  Local(p) OPEN by 8 returns_twice (C4): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(Buffer) OPEN by 8 returns_twice (C4): call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_N1{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(p) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_N2{{$}}
// CELLS-NEXT: {{^}}  Local(Arr) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells CPointer::CPointer{{$}}
// CELLS-LABEL: {{^}}cells fg_N3{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 2 store value: store @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(Pointer) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(CXXConstructExpr) OPEN by 8 call argument: call @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_N4{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 10 ptr: ptr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(n) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_N5{{$}}
// CELLS-NEXT: {{^}}  Local(Object) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-LABEL: {{^}}cells fg_N6{{$}}
// CELLS-NEXT: {{^}}  Local(_pHolder) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_N7{{$}}
// CELLS-NEXT: {{^}}  Local(bSecond) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 2 store value: store @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_N8{{$}}
// CELLS-NEXT: {{^}}  Local(x) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_N10{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 2 store value: store @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(pp) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U1{{$}}
// CELLS-NEXT: {{^}}  Local(_bChoose) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 2 store value: store @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells fg_U3{{$}}
// CELLS-LABEL: {{^}}cells fg_U5{{$}}
// CELLS-NEXT: {{^}}  Local(Object) OPEN by 10 ptr: ptr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells COuter::COuter{{$}}
// CELLS-LABEL: {{^}}cells fg_U6{{$}}
// CELLS-LABEL: {{^}}cells fg_U8{{$}}
// CELLS-NEXT: {{^}}  Local(Arr) OPEN by 10 ptr: ptr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-LABEL: {{^}}cells CBase::CBase{{$}}
// CELLS-LABEL: {{^}}cells CLeft::CLeft{{$}}
// CELLS-LABEL: {{^}}cells CRight::CRight{{$}}
// CELLS-LABEL: {{^}}cells CTwice::CTwice{{$}}
// CELLS-LABEL: {{^}}cells fg_U9{{$}}
// CELLS-LABEL: {{^}}cells UPun::UPun{{$}}
// CELLS-LABEL: {{^}}cells fg_U11{{$}}
// CELLS-LABEL: {{^}}cells fg_U12{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_U12Throwing{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_S7{{$}}
// CELLS-NEXT: {{^}}  Local(i) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(Arr) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_S12{{$}}
// CELLS-NEXT: {{^}}  Local(x) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(n) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_Folding{{$}}
// CELLS-NEXT: {{^}}  Local(i) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_bChoose) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_pp) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(_pPair) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(x) OPEN by 6 addr: addr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(y) OPEN by 6 addr: addr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(Pair) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(Arr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#1(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Temporary#2(MaterializeTemporaryExpr) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(r14) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(r15) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(r16) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(r17) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_Iterators{{$}}
// CELLS-NEXT: {{^}}  Local(It) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(Copy) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-LABEL: {{^}}cells CRef::CRef{{$}}
// CELLS-LABEL: {{^}}cells fg_DerefConditional{{$}}
// CELLS-NEXT: {{^}}  Local(_bChoose) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(First) OPEN by 6 addr: addr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(Second) OPEN by 6 addr: addr @{{[0-9]+:[0-9]+}}{{$}}
// CELLS-NEXT: {{^}}  Local(Copy) EXACT{{$}}
// CELLS-LABEL: {{^}}cells CAssigned::operator={{$}}
// CELLS-LABEL: {{^}}cells CAssigned::CAssigned{{$}}
// CELLS-LABEL: {{^}}cells fg_AssignmentResult{{$}}
// CELLS-NEXT: {{^}}  Local(Left) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-NEXT: {{^}}  Local(Right) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
// CELLS-LABEL: {{^}}cells SDmi::SDmi{{$}}
// CELLS-LABEL: {{^}}cells fg_F2{{$}}
// CELLS-NEXT: {{^}}  Local(s) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-LABEL: {{^}}cells fg_F2Pair{{$}}
// CELLS-NEXT: {{^}}  Local(s) EXACT{{$}}
// CELLS-LABEL: {{^}}cells CInner3::CInner3{{$}}
// CELLS-LABEL: {{^}}cells COuter3::COuter3{{$}}
// CELLS-LABEL: {{^}}cells fg_F3{{$}}
// CELLS-NEXT: {{^}}  Local(s) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-NEXT: {{^}}  Local(q) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_F5{{$}}
// CELLS-NEXT: {{^}}  Local(q) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_F5b{{$}}
// CELLS-NEXT: {{^}}  Local(_h) OPEN by 27 a class that runs code of its own (C3){{$}}
// CELLS-NEXT: {{^}}  Local(q) EXACT{{$}}
// CELLS-LABEL: {{^}}cells CInner6::CInner6{{$}}
// CELLS-LABEL: {{^}}cells CInner6::operator={{$}}
// CELLS-LABEL: {{^}}cells CH6::CH6{{$}}
// CELLS-LABEL: {{^}}cells fg_F6{{$}}
// CELLS-NEXT: {{^}}  Local(_Src) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(h) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(q) EXACT{{$}}
// CELLS-LABEL: {{^}}cells L7::L7{{$}}
// CELLS-LABEL: {{^}}cells L7::operator={{$}}
// CELLS-LABEL: {{^}}cells L6::L6{{$}}
// CELLS-LABEL: {{^}}cells L6::operator={{$}}
// CELLS-LABEL: {{^}}cells L5::L5{{$}}
// CELLS-LABEL: {{^}}cells L5::operator={{$}}
// CELLS-LABEL: {{^}}cells L4::L4{{$}}
// CELLS-LABEL: {{^}}cells L4::operator={{$}}
// CELLS-LABEL: {{^}}cells L3::L3{{$}}
// CELLS-LABEL: {{^}}cells L3::operator={{$}}
// CELLS-LABEL: {{^}}cells L2::L2{{$}}
// CELLS-LABEL: {{^}}cells L2::operator={{$}}
// CELLS-LABEL: {{^}}cells L1::L1{{$}}
// CELLS-LABEL: {{^}}cells L1::operator={{$}}
// CELLS-LABEL: {{^}}cells fg_F7{{$}}
// CELLS-NEXT: {{^}}  Local(y) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_F7Pair{{$}}
// CELLS-NEXT: {{^}}  Local(t) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(s) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(y) EXACT{{$}}
// CELLS-LABEL: {{^}}cells CBase9::CBase9{{$}}
// CELLS-LABEL: {{^}}cells CDerived9::~CDerived9{{$}}
// CELLS-LABEL: {{^}}cells CDerived9::CDerived9{{$}}
// CELLS-LABEL: {{^}}cells fg_F9{{$}}
// CELLS-NEXT: {{^}}  Local(_p) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(pD) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_F9Pair{{$}}
// CELLS-NEXT: {{^}}  Local(_p) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(pB) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_WeakAddress{{$}}
// CELLS-NEXT: {{^}}  Local(f) EXACT{{$}}
// CELLS-LABEL: {{^}}cells fg_RangeFor{{$}}
// CELLS-NEXT: {{^}}  Local(__begin1) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(__end1) EXACT{{$}}
// CELLS-NEXT: {{^}}  Local(p) EXACT{{$}}
