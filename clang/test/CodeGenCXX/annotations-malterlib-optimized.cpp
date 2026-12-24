// An annotated member of Malterlib doesn't hide from the optimizer that a pointer that was moved from is null: swapping two owners by three moves tests and releases nothing. With another annotation on the member it can't tell.
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -O2 -o - %s | FileCheck %s
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm -O2 -DOTHER -o - %s | FileCheck %s --check-prefix=OTHER

#ifdef OTHER
#define OWNED [[clang::annotate("other-owned-part")]]
#else
#define OWNED [[clang::annotate("malterlib-owned-part")]]
#endif

struct CData {
  int m_nReferences;
};
void fg_Destroy(CData *_pData);

struct CShared {
  CShared(CShared &&_Other) : m_pData(_Other.m_pData) {
    _Other.m_pData = nullptr;
  }
  CShared &operator=(CShared &&_Other) {
    f_Release();
    m_pData = _Other.m_pData;
    _Other.m_pData = nullptr;
    return *this;
  }
  ~CShared() { f_Release(); }

  void f_Release() {
    if (m_pData &&
        __atomic_sub_fetch(&m_pData->m_nReferences, 1, __ATOMIC_ACQ_REL) == 0)
      fg_Destroy(m_pData);
  }

  OWNED CData *m_pData;
};

// CHECK-LABEL: define {{.*}}fg_MovedFrom
// CHECK-NEXT: entry:
// CHECK-NEXT: ret i1 true
// OTHER-LABEL: define {{.*}}fg_MovedFrom
// OTHER: icmp eq ptr
bool fg_MovedFrom(CData *_pData) {
  struct CMoved {
    OWNED CData *m_pData;
  } From{_pData};
  CMoved To{From.m_pData};
  From.m_pData = nullptr;
  (void)To;
  return From.m_pData == nullptr;
}

// CHECK-LABEL: define {{.*}}fg_Swap
// CHECK-NOT: atomicrmw
// CHECK-NOT: br
// CHECK: ret void
// OTHER-LABEL: define {{.*}}fg_Swap
// OTHER: atomicrmw
void fg_Swap(CShared &__restrict _Left, CShared &__restrict _Right) {
  CShared Temporary(static_cast<CShared &&>(_Left));
  _Left = static_cast<CShared &&>(_Right);
  _Right = static_cast<CShared &&>(Temporary);
}
