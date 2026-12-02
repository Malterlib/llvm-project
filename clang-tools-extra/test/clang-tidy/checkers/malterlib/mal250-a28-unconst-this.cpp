// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 28, item 1 (CONTRACTS.md §2.5.0, "A cast that removes const forms a view", its refinement): `this` names
// a declaration, the object the member function is called on, so `const_cast<C *>(this)` in a const member function of
// a collection class is nothing for the rules, whatever is annotated with that class. Assignment 29 item 3: so is the
// same cast on the function's own unannotated parameter (a limit shared with the old engine, pinned by both RUN lines).
#include "malterlib-actor-phase.h"

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T *f_GetFirst(); };
template <typename T> struct TCPointers
{
	using value_type = T *;
	T *f_Smallest();
	// A const lookup that calls its non-const twin (the real TCPackedMap's const lookups do so): `this` names the
	// object the member function is called on; what it does to itself is judged at its calls.
	T *f_Smallest() const { return const_cast<TCPointers *>(this)->f_Smallest(); } // C
	void f_Insert(T *_p);
	// The same cast on a pointer parameter of the collection type: the function's own parameter names a declaration
	// (CONTRACTS.md §2.5.0, "A const-removing cast, narrowed", Assignment 29): a limit shared with the old engine, which
	// reports neither (the actor gives fs_Fill its annotated collection through a pointer to const).
	static void fs_Fill(TCPointers const *_pCollection, T *_p)
	{
		const_cast<TCPointers *>(_pCollection)->f_Insert(_p); // LIMIT
	}
};
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCPointers<CEntry> mp_Ptrs;
	CEntry *f_First() const { return mp_Ptrs.f_Smallest(); } // C
	void f_Fill() { TCPointers<CEntry>::fs_Fill(&mp_Ptrs, &g_Foreign); } // wrong: the LIMIT above
};
