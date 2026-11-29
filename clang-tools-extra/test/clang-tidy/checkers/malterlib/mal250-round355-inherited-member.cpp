// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 355, stable-members finding 2: the member form of DMibReturnsPart
// sees the object through a derived-to-base conversion of `this` (an
// inherited Member), implicit or written, that removes no const; another
// object of the base type is still not the object (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NR355M { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CBase
{
	NR355M::TCVector<int> m_Y;
};
struct CA : CPhaseActor, CBase
{
	DMibReturnsPart(m_Y) int const &f_Implicit() const { return m_Y[0]; } // C (reported by 8fe8fa338d25): implicitly
	DMibReturnsPart(m_Y) int const &f_Arrow() const { return this->m_Y[0]; } // C (reported by 8fe8fa338d25): this->
	DMibReturnsPart(m_Y) int const &f_Star() const { return (*this).m_Y[0]; } // C (reported by 8fe8fa338d25): (*this).
	DMibReturnsPart(m_Y) int const &f_Qualified() const { return CBase::m_Y[0]; } // C (reported by 8fe8fa338d25): CBase::
	DMibReturnsPart(m_Y) int const &f_Cast() const { return static_cast<CBase const *>(this)->m_Y[0]; } // C (reported by 8fe8fa338d25): static_cast to the base
	DMibReturnsPart(m_Y) int const &f_Other(CBase const &_Other) const { return _Other.m_Y[0]; } // W: another object of the base type
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not{{.*}}
	DMibReturnsPart(m_Y) int const &f_OtherPointer(CBase const *_pOther) const { return static_cast<CBase const *>(_pOther)->m_Y[0]; } // W: another object through a cast
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'f_OtherPointer' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here {{.*}}
};
