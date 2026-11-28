// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 336, stable finding 2: a range-for loop variable stands for an
// element only when bound to the element itself (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
namespace NP { template <typename T> struct TCVector {
  T &operator [] (int); T const &operator [] (int) const;
  T *begin(); T *end(); T const *begin() const; T const *end() const; T *mp_pData; }; }
struct CData { NP::TCVector<int> m_Vec; };
long const *fg_First(DMibReturnsPart() CData const &_Data) {
  for (long const &Value : _Data.m_Vec)
    return &Value; // W (not reported by 2548c50cbdb0) a converted element, a temporary
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:12: warning: 'fg_First' is declared to return a part of what it is given (DMibReturnsPart), but what it{{.*}}
  return nullptr;
}
long const *fg_FirstUnannotated(CData const &_Data) {
  for (long const &Value : _Data.m_Vec)
    return &Value;
  return nullptr;
}
int const *fg_Element(DMibReturnsPart() CData const &_Data) {
  for (int const &Value : _Data.m_Vec)
    return &Value; // C the element itself
  return nullptr;
}
struct CApp : CPhaseActor {
  TCFuture<long> f_Use() {
    long const *p = fg_First(mp_Data);
    long const *q = fg_FirstUnannotated(mp_Data);
    co_await fg_Suspend();
    co_return *p + *q; // W q; p credited by the declaration, whose return list E now reports
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:21: warning: 'q' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
  }
  DMibSetInConstructor CData mp_Data;
};
