// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 (Opus static-storage 1): a member initializer of an annotated
// member that depends on a template's parameters, in a class template or in
// a constructor template, is never asked of in the pattern (it crashed). The
// round 321 rewrite verifies the template as written, not its instantiations:
// what depends on its parameters isn't judged (lines marked // W must warn,
// // C clean).
#include "malterlib-actor-phase.h"
struct CDescription { int m_N; };
inline constexpr CDescription gc_Description{1};
template <typename T> struct THolder
{
	THolder(T const *_p) : m_p(_p) {} // C (round 321 rewrite: limits, templates: a dependent initializer is not judged, instantiations are not verified)
	DMibStaticStorage T const *m_p;
};
template <typename T> struct THolderFixed
{
	THolderFixed(CDescription const *_p) : m_p(_p) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
	DMibStaticStorage CDescription const *m_p;
};
struct CPlain
{
	template <typename T> CPlain(T const *_p) : m_p(_p) {} // C (round 321 rewrite: limits, templates: a dependent initializer is not judged, instantiations are not verified)
	DMibStaticStorage void const *m_p;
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
