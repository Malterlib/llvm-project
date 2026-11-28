// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, stable finding 3: one helper for the creditable member steps
// (not mutable, not a reference, not a union member), also of
// DMibReturnsPart(Member) (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NP { template <typename T> struct TCVector {
  T &operator [] (int); T const &operator [] (int) const;
  T *begin(); T *end(); T const *begin() const; T const *end() const; T *mp_pData; }; }
union UValue {
  UValue() : m_Vec() {}
  DMibReturnsPart(m_Vec) NP::TCVector<int> const &f_Vec() const { return m_Vec; }
  const NP::TCVector<int> m_Vec;
  NP::TCVector<float> m_Other;
};
struct CPlain {
  DMibReturnsPart(m_Vec) NP::TCVector<int> const &f_Vec() const { return m_Vec; }
  const NP::TCVector<int> m_Vec;
};
struct CApp : CPhaseActor {
  TCFuture<int> f_Use() {
    int const *p = &mp_Value.f_Vec()[0];
    int const *q = &mp_Value.m_Vec[0];
    int const *r = &mp_Plain.f_Vec()[0];
    co_await fg_Suspend();
    co_return *p + *q + *r; // W p (not reported by 2548c50cbdb0) and q: a member of a union; C r
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:21: warning: 'q' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
  }
  void f_Switch() { mp_Value.m_Other = {}; }
  UValue mp_Value;
  CPlain mp_Plain;
};
