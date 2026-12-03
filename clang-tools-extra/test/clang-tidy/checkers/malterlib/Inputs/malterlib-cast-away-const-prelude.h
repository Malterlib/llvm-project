// Stand-ins for the real annotations (Malterlib_Core_TidyAnnotations.h) and the lit header's actor, so that each test
// compiles on its own. DMibCastsAwayConst is the proposed annotation.
#pragma once
#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]
#define DMibReturnsPart(...) [[clang::annotate("malterlib-returns-part", #__VA_ARGS__)]]
#define DMibActorEntries(...) [[clang::annotate("malterlib-actor-entries", #__VA_ARGS__)]]
#define DMibActorEntriesOf(d_Member) [[clang::annotate("malterlib-actor-entries-of", #d_Member)]]
#define DMibStaticStorage [[clang::annotate("malterlib-static-storage")]]
#define DMibSetInConstructor [[clang::annotate("malterlib-set-in-constructor")]]
using umint = unsigned long;
struct CPhaseActor { virtual ~CPhaseActor() = default; };
struct CEntry { int m_Value = 0; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T *f_GetFirst(); };
// The cast helper: DMibReturnsPart() alone (a call is the site, with consumption; the cast in its body is handed to the
// caller).
template <typename tf_CType> tf_CType &fg_RemoveQualifiers(DMibReturnsPart() tf_CType const &_In)
{
	return const_cast<tf_CType &>(_In); // C: handed to the caller
}
