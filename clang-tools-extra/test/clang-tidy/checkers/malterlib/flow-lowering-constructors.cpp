// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: dump}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s --enable-var-scope

// Constructors: the initializers, initdone after each, the subobjects made
// destroyed on an exception; delegating, inheriting and implicit ones
// (LOWERING.md §7).
struct CMember {
  CMember(int *_pValue);
  ~CMember();
  int *m_pValue;
};
struct CBase {
  CBase(int *_pValue);
  virtual ~CBase();
  int m_Base;
};
int g_Value;

// The initializers in the order of the class, each followed by initdone; a
// default member initializer; a member made without an initializer written;
// the members made are destroyed if a later initializer throws.
struct CDerived : CBase {
  CDerived() : CBase(&g_Value), m_First(&m_Base), m_pSecond(m_First.m_pValue) {}
// CHECK-LABEL: root CDerived::CDerived function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This.Base(CBase) CBase::CBase [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B8
// CHECK:  B2
// CHECK-NEXT: initdone This.Base(CBase)  ;{{.*}}
// CHECK-NEXT: construct This.Field(m_First) CMember::CMember [&This.Field(m_Base)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B6
// CHECK:  B3
// CHECK-NEXT: initdone This.Field(m_First)  ;{{.*}}
// CHECK-NEXT: %1 = load This.Field(m_First).Field(m_pValue)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_pSecond) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_pSecond)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_Third) [num]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_Third)  ;{{.*}}
// CHECK-NEXT: construct This.Field(m_Fourth) CMember::CMember [&This.Field(m_Third)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B4 !B5
// CHECK:  B4
// CHECK-NEXT: initdone This.Field(m_Fourth)  ;{{.*}}
// CHECK-NEXT: goto -> B7
// CHECK:  B5
// CHECK-NEXT: dtor This.Field(m_First) CMember::~CMember  ;{{.*}}
// CHECK-NEXT: goto -> B6
// CHECK:  B6
// CHECK-NEXT: dtor This.Base(CBase) CBase::~CBase  ;{{.*}}
// CHECK-NEXT: goto -> B8
// CHECK-LABEL: root CDerived::~CDerived function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Field(m_Fourth) CMember::~CMember  ;{{.*}}
// CHECK-NEXT: dtor This.Field(m_First) CMember::~CMember  ;{{.*}}
// CHECK-NEXT: dtor This.Base(CBase) CBase::~CBase  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CMember m_First;
  int *m_pSecond;
  int m_Third = 3;
  CMember m_Fourth{&m_Third};
};

// A delegating constructor initializes the whole object.
struct CDelegating {
  CDelegating(int *_pValue) : m_pValue(_pValue) {}
// CHECK-LABEL: root CDelegating::CDelegating function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(_pValue) _pValue  ;{{.*}}
// CHECK-NEXT: decl Local(_pValue)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(_pValue)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_pValue) [%1]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_pValue)  ;{{.*}}
// CHECK-NEXT: goto -> B2
  CDelegating() : CDelegating(&g_Value) {}
// CHECK-LABEL: root CDelegating::CDelegating function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct This CDelegating::CDelegating [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This  ;{{.*}}
// CHECK-NEXT: goto -> B3
  int *m_pValue;
};

// An inheriting constructor, as the class has it once it is used, and an
// implicit default constructor.
struct CInheriting : CBase {
// CHECK-LABEL: root CInheriting::~CInheriting function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Base(CBase) CBase::~CBase  ;{{.*}}
// CHECK-NEXT: goto -> B2
  using CBase::CBase;
// CHECK-LABEL: root CInheriting::CBase function
// CHECK:  B0 entry
// CHECK-NEXT: param Local(#param0)  ;{{.*}}
// CHECK-NEXT: decl Local(#param0)  ;{{.*}}
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: %1 = load Local(#param0)  ;{{.*}}
// CHECK-NEXT: construct inherited This.Base(CBase) CBase::CBase [%1] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Base(CBase)  ;{{.*}}
// CHECK-NEXT: store init This.Field(m_pExtra) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_pExtra)  ;{{.*}}
// CHECK-NEXT: goto -> B3
  int *m_pExtra = &g_Value;
};
struct CImplicit {
// CHECK-LABEL: root CImplicit::~CImplicit function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: dtor This.Field(m_Member) CMember::~CMember  ;{{.*}}
// CHECK-NEXT: goto -> B2
// CHECK-LABEL: root CImplicit::CImplicit function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: store init This.Field(m_pValue) [&Global(g_Value)]  ;{{.*}}
// CHECK-NEXT: initdone This.Field(m_pValue)  ;{{.*}}
// CHECK-NEXT: construct This.Field(m_Member) CMember::CMember [null] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B4
// CHECK:  B2
// CHECK-NEXT: initdone This.Field(m_Member)  ;{{.*}}
// CHECK-NEXT: goto -> B3
  int *m_pValue = &g_Value;
  CMember m_Member{nullptr};
};
void fg_Use() { CInheriting Inheriting(&g_Value); CImplicit Implicit; }
// CHECK-LABEL: root fg_Use function
// CHECK:  B0 entry
// CHECK-NEXT: goto -> B1
// CHECK:  B1
// CHECK-NEXT: construct Local(Inheriting) CInheriting::CBase [&Global(g_Value)] throws  ;{{.*}}
// CHECK-NEXT: goto -> B2 !B6
// CHECK:  B2
// CHECK-NEXT: decl Local(Inheriting)  ;{{.*}}
// CHECK-NEXT: construct Local(Implicit) CImplicit::CImplicit throws  ;{{.*}}
// CHECK-NEXT: goto -> B3 !B4
// CHECK:  B3
// CHECK-NEXT: decl Local(Implicit)  ;{{.*}}
// CHECK-NEXT: dtor Local(Implicit) CImplicit::~CImplicit  ;{{.*}}
// CHECK-NEXT: scopeend Local(Implicit)  ;{{.*}}
// CHECK-NEXT: dtor Local(Inheriting) CInheriting::~CInheriting  ;{{.*}}
// CHECK-NEXT: scopeend Local(Inheriting)  ;{{.*}}
// CHECK-NEXT: goto -> B5
// CHECK:  B4
// CHECK-NEXT: dtor Local(Inheriting) CInheriting::~CInheriting  ;{{.*}}
// CHECK-NEXT: scopeend Local(Inheriting)  ;{{.*}}
// CHECK-NEXT: goto -> B6

