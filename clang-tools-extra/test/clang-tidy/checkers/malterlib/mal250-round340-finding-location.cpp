// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 340, static-storage finding 1: a verification finding is never
// dropped for lack of a source location: at the implicit object argument of
// `p->f()` or of a call on implicit `this` it is reported at the call (lines
// marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CDesc
{
	int m_Value = 0;
	TCFuture<int> f_Read(DMibStaticStorage this CDesc const &_Self)
	{
		co_await fg_Wait();
		co_return _Self.m_Value;
	}
	TCFuture<int> f_Implicit() const { return f_Read(); } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_Self' is declared to refer to what has static storage duration (DMibStaticStorage), but {{.*}}
	TCFuture<int> f_This() const { return this->f_Read(); } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_Self' is declared to refer to what has static storage duration (DMibStaticStorage), but {{.*}}
	TCFuture<int> f_Star() const { return (*this).f_Read(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_Self' is declared to refer to what has static storage duration (DMibStaticStorage), but {{.*}}
};
inline constinit CDesc const gc_Desc{};
TCFuture<int> fg_Arrow() { CDesc Local; CDesc *pLocal = &Local; return pLocal->f_Read(); } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_Self' is declared to refer to what has static storage duration (DMibStaticStorage), but {{.*}}
TCFuture<int> fg_Dot() { CDesc Local; return Local.f_Read(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: '_Self' is declared to refer to what has static storage duration (DMibStaticStorage), but {{.*}}
TCFuture<int> fg_Static() { CDesc const *pDesc = &gc_Desc; return pDesc->f_Read(); } // W (not reported by 2cf11641e6c3) a pointer's pointee is proven only through an annotated pointer, as `(*pDesc).f_Read()` is reported
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_Self' is declared to refer to what has static storage duration (DMibStaticStorage), but {{.*}}
TCFuture<int> fg_Smart(NMib::NStorage::TCSharedPointer<CDesc> const &_pDesc) { return _pDesc->f_Read(); } // W (not reported by 2cf11641e6c3)
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_Self' is declared to refer to what has static storage duration (DMibStaticStorage), but {{.*}}
