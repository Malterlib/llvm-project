// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=ACTOR -std=c++23-or-later %s malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=KEEPS -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 334, stable finding 2: a verified annotation on a function with no
// body of its own (defaulted, deleted) is a misuse at the declaration,
// credited nowhere (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
struct CDesc { int m_Value = 0; };
namespace NR334 { template <typename T> struct TCVector { T &operator [] (int); T const &operator [] (int) const; }; }
struct CBox
{
	CBox &operator = (DMibReturnsPart() CBox const &_Other) = default; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:8: warning: 'operator=' is declared DMibReturnsPart, but has no body of its own to verify, being defau{{.*}}
	CBox &f_Same(DMibReturnsPart() CBox &_Other);
	NR334::TCVector<int> m_V;
};
struct COutOfLine
{
	COutOfLine &operator = (DMibReturnsPart() COutOfLine const &_Other);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:14: warning: 'operator=' is declared DMibReturnsPart, but has no body of its own to verify, being defau{{.*}}
	int m_Value = 0;
};
COutOfLine &COutOfLine::operator = (DMibReturnsPart() COutOfLine const &_Other) = default; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'operator=' is declared DMibReturnsPart, but has no body of its own to verify, being defau{{.*}}
DMibStaticStorage CDesc const *fg_Deleted() = delete; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:32: warning: 'fg_Deleted' is declared DMibStaticStorage, but has no body of its own to verify, being de{{.*}}
DMibReturnsThreadLocal CPlain &fg_DeletedThread() = delete; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:32: warning: 'fg_DeletedThread' is declared DMibReturnsThreadLocal, but has no body of its own to verif{{.*}}
struct CRun { TCFuture<int> operator () () const; };
struct CKeeper
{
	CKeeper(DMibKeepsGivenFunction CRun _f) = delete; // W (not reported by 026fb01c1dce)
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:2: warning: 'CKeeper' is declared DMibKeepsGivenFunction, but has no body of its own to verify, being {{.*}}
};
struct CApp : CPhaseActor
{
	TCFuture<int> f_Assigned()
	{
		int const *p = &(mp_PlainBox = mp_FixedBox).m_V[0];
		co_await fg_Suspend();
		co_return *p; // W (not reported by 026fb01c1dce) not credited by the defaulted operator =
// CHECK-MESSAGES-ACTOR: :[[@LINE-1]]:14: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
	}
	DMibSetInConstructor CBox mp_FixedBox;
	CBox mp_PlainBox;
};
