// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 352, stable-members finding 2: the member form of DMibReturnsPart
// names the object by the same shared routine as the object form: a local
// reference or pointer made from `this` is `this`; one made from another
// object isn't (lines marked // W must warn, // C must stay clean).
#include "malterlib-concurrency.h"
namespace NR352M { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CApp : CActor
{
	DMibReturnsPart(mp_Values) int const *f_Reference() const { auto const &R = *this; return &R.mp_Values[0]; } // C (reported by d30e1c652e01)
	DMibReturnsPart(mp_Values) int const *f_Pointer() const { CApp const *p = this; return &p->mp_Values[0]; } // C (reported by d30e1c652e01)
	DMibReturnsPart(mp_Values) int const *f_Direct() const { return &this->mp_Values[0]; } // C
	DMibReturnsPart(mp_Values) int const *f_Other(CApp const &_Other) const { CApp const *p = &_Other; return &p->mp_Values[0]; } // W another object
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not{{.*}}
	DMibReturnsPart(mp_Values) int const *f_OtherReference(CApp const &_Other) const { auto const &R = _Other; return &R.mp_Values[0]; } // W another object
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'f_OtherReference' is declared to return a part of what it is given (DMibReturnsPart), but what it returns her{{.*}}
	DMibSetInConstructor NR352M::TCVector<int> mp_Values;
};
