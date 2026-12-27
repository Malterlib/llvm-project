// RUN: clang-tidy %s '-checks=-*,malterlib-*,-malterlib-*naming,-malterlib-conceptual-prefix,-malterlib-header-declarations-only,-malterlib-member-order' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not=warning: --implicit-check-not=error:
// RUN: clang-tidy %s '-checks=-*,malterlib-*,-malterlib-*naming,-malterlib-conceptual-prefix,-malterlib-header-declarations-only,-malterlib-member-order' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not=warning: --implicit-check-not=error:

// Two member classes of a template can each be a base of the other where only
// the template is seen. What is told of a class by its bases (a collection, an
// owning pointer, an actor handle) ends on them. No instantiation is possible,
// so nothing is reported of them; the class at the end shows that the file was
// gone through.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"

TCFuture<int> fg_Suspend();
template <typename tf_CType> void fg_Use(tf_CType const &_Value);
extern int *g_pInt;

template <typename t_CType> struct TCOuter {
  struct CFirst;
  struct CSecond;
};

template <typename t_CType>
struct TCOuter<t_CType>::CFirst : TCOuter<t_CType>::CSecond {
  int m_First;
  DMibOwnedPart int *m_pOwned;
  void f_Look() const;
};

template <typename t_CType>
struct TCOuter<t_CType>::CSecond : TCOuter<t_CType>::CFirst {
  int m_Second;
  CFirst m_Member;
  DMibOwnedPart CFirst *m_pMember;

  DMibReturnsPart() int &f_Part() {
    CSecond *pThis = this;
    {
      CSecond &This = *pThis;
      pThis = &This;
    }
    return pThis->m_Second;
  }
  static TCFuture<int> fs_Coroutine(CFirst _First, CSecond _Second) {
    CFirst Copy = _First;
    CFirst &Reference = Copy;
    co_await fg_Suspend();
    fg_Use(Reference);
    fg_Use(_Second);
    co_return Copy.m_First;
  }
  static void fs_Closures() {
    CFirst Local;
    auto Coroutine = [Local]() -> TCFuture<int> {
      co_await fg_Suspend();
      fg_Use(Local);
      co_return 1;
    };
    auto Function = [&](auto _Value) { Local = _Value; };
    Function(Local);
  }
};

template <typename tf_CType>
void fg_Free(typename TCOuter<tf_CType>::CFirst *_pFirst) {
  auto Copy = *_pFirst;
  int *pInt = &Copy.m_First;
  fg_Use(*pInt);
  fg_Use(Copy);
}

// CHECK: :[[@LINE+1]]:1: warning: 'CPlain' should be declared with 'struct', like Malterlib types are [malterlib-struct-not-class]
class CPlain {
public:
  int m_Value;
};
