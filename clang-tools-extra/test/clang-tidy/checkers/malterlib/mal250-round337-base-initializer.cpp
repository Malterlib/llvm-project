// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 337, static-storage finding 2: in the initializer of a base class B,
// the members of B and of its bases, of the bases initialized after B, and
// the class's own members are before their value; those of a base
// initialized before B have it (lines marked // W must warn, // C must stay
// clean).
#include "malterlib-actor-phase.h"
inline constexpr int gc_X = 1;
struct CFirst { DMibStaticStorage int const *m_pFirst = &gc_X; };
struct CBaseOfHolder { DMibStaticStorage int const *m_pBelow = &gc_X; };
struct CHolder : CBaseOfHolder
{
	CHolder(DMibStaticStorage int const *_p) : m_p(_p) {}
	DMibStaticStorage int const *m_p = nullptr;
};
struct CLater { DMibStaticStorage int const *m_pLater = &gc_X; };
struct CDerived : CFirst, CHolder, CLater
{
	CDerived(int) : CHolder(m_pFirst) {} // W (redecided after round 342: nothing through the object in a base initializer)
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_p' is declared to point to what has static storage duration (DMibStaticSt{{.*}}
	CDerived(long) : CHolder(m_p) {} // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	CDerived(short) : CHolder(m_pBelow) {} // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	CDerived(char) : CHolder(m_pLater) {} // W (not reported by 31f22b1feb8a)
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	CDerived(bool) : CHolder(m_pOwn) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but wha{{.*}}
	CDerived(double) : CHolder(&gc_X) {} // C
	DMibStaticStorage int const *m_pOwn = &gc_X;
};
