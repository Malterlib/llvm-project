// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Fix list 17 (the sanitizer lane, C and D): an initializer list reached through the parent map can be its SYNTACTIC
// form, of which clang's isTransparent() asserts; what a braced value of one element is (bracedValue) and how far a
// suspension's parts reach before it (partsBefore) ask it of the semantic form. Both inputs, in the default
// configuration, aborted an assertions build; their reports are those of the semantic form.
#include "malterlib-actor-phase.h"
#include <initializer_list>

TCFuture<int> fg_Wait();
int g_Int;

// The braced value of a `co_return` (C).
DMibStaticStorage TCFuture<int const *> fg_E() { co_await fg_Wait(); co_return {&g_Int}; }

// A suspension inside the braces of an initializer list's element (D).
struct CS { DMibStaticStorage char const *m_p; };
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
TCFuture<char const *> fg_Get();
TCFuture<int> fg_F()
{
	std::initializer_list<CS> List = {{co_await fg_Get()}};
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
	co_return 0;
}
