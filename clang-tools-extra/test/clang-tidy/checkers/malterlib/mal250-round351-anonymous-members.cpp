// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 351, static-storage finding 1: every reader of a constructor's
// member initializer uses the member it initializes whether it is direct or
// reached through anonymous structs or unions (getAnyMember): the
// initializer of a DMibStaticStorage pointer or reference member in an
// anonymous struct, and of one in an anonymous union inside an anonymous
// struct, is verified like a direct member's (lines marked // W must warn,
// // C must stay clean).
#include "malterlib-actor-phase.h"
inline constexpr int gc_Value = 1;
struct CAnon
{
	struct
	{
		DMibStaticStorage int const *m_p = nullptr;
	};
	CAnon(int const *_p) : m_p(_p) {} // W (not reported by 81043598c645)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
	CAnon() : m_p(&gc_Value) {} // C
};
struct CAnonReference
{
	struct
	{
		DMibStaticStorage int const &m_r;
	};
	CAnonReference(int const &_r) : m_r(_r) {} // W (not reported by 81043598c645)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_r' is declared to refer to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
	CAnonReference() : m_r(gc_Value) {} // C
};
struct CAnonUnion
{
	struct
	{
		union
		{
			DMibStaticStorage int const *m_pInUnion; // W a misuse: a union member
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_pInUnion' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation {{.*}}
		};
		int m_Other;
	};
	CAnonUnion(int const *_p) : m_pInUnion(_p), m_Other(0) {} // C the annotation on a union member is a misuse, reported at it, credited nowhere
};
struct CDirect
{
	DMibStaticStorage int const *m_p = nullptr;
	CDirect(int const *_p) : m_p(_p) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it he{{.*}}
};
