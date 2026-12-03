#pragma once

// The declarations the tests of malterlib-cast-away-const use, beside the
// concurrency stand-ins (moves, futures, actors, coroutines).
#include "malterlib-concurrency.h"

// The annotation (PROPOSAL §2.1; its name is provisional).
#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]

using umint = unsigned long;
using NMib::fg_Move;

// The cast helper in the proposal's form (§2.3.5): DMibReturnsPart() on the
// parameter whose const its result doesn't have, nothing else.
template <typename tf_CType>
tf_CType &fg_RemoveQualifiers(DMibReturnsPart() tf_CType const &_In)
{
	return const_cast<tf_CType &>(_In);
}
// Its overload for what isn't const, and its volatile one, take no const away.
template <typename tf_CType>
tf_CType &fg_RemoveQualifiers(tf_CType &_In)
{
	return _In;
}
template <typename tf_CType>
tf_CType &fg_RemoveQualifiers(tf_CType volatile &_In)
{
	return const_cast<tf_CType &>(_In);
}

// The standard library and the C library, from a system header as they are.
#include "malterlib-cast-away-const-system.h"

struct CEntry
{
	int m_Value = 0;
};
inline CEntry g_Entry;
inline CEntry const gc_Entry{};
inline int g_Int = 0;
inline int const gc_Int = 0;
inline constexpr int gc_Constexpr = 0;
