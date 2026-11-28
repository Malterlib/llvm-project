// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 (Opus static-storage 1): a member initializer of an annotated
// member that depends on a template's parameters, in a class template or in
// a constructor template, is never asked of in the pattern (it crashed). The
// verification runs on what clang instantiated, never on the pattern: each
// instantiation is verified, a template nothing instantiates isn't (lines
// marked // W must warn, // C clean).
#include "malterlib-actor-phase.h"
struct CDescription { int m_N; };
inline constexpr CDescription gc_Description{1};
template <typename T> struct THolder
{
	THolder(T const *_p) : m_p(_p) {} // W (instantiated: verified in each instantiation, `&Local` isn't static)
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
	DMibStaticStorage T const *m_p;
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
};
template <typename T> struct THolderFixed
{
	THolderFixed(CDescription const *_p) : m_p(_p) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
	DMibStaticStorage CDescription const *m_p;
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
};
struct CPlain
{
	template <typename T> CPlain(T const *_p) : m_p(_p) {} // W (instantiated: verified in its instantiation)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
	DMibStaticStorage void const *m_p;
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but has no default member initializer{{.*}}
};
template <typename T> struct THolderOnlyPattern
{
	THolderOnlyPattern(T const *_p) : m_p(_p) {} // C (never instantiated)
	DMibStaticStorage T const *m_p;
};
void fg_Make()
{
	CDescription Local{2};
	THolder<CDescription> Static(&gc_Description);
	THolder<CDescription> Unknown(&Local);
	THolderFixed<int> Fixed(&Local);
	CPlain Plain(&Local);
	(void)Static;
	(void)Unknown;
	(void)Fixed;
	(void)Plain;
}
