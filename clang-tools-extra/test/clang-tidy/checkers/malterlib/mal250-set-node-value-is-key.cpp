// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A set's node holds only its key, and the node's `f_Value()` gives that key (TCMapNode<t_CKey, CMapSet>): a part of the node,
// declared DMibReturnsPart like the map node's, so that a lookup declared to return a part of the tree's node that gives
// `&pData->f_Value()` is verified for the set too. A node accessor that is not declared decides nothing: what the lookup
// gives is not proven (W). The declaration is the contract (the annotated header must carry it); the check gives no part of a
// node's key through an undeclared accessor. W: reported, C: clean.
#include "malterlib-actor-phase.h"
struct CMapSet {};
template <typename t_CKey, typename t_CValue>
struct TCNode
{
	t_CKey mp_Key;
	t_CValue mp_Value;
	DMibReturnsPart() t_CValue const &f_Value() const & noexcept { return mp_Value; }
};
template <typename t_CKey>
struct TCNode<t_CKey, CMapSet>
{
	t_CKey mp_Key;
	DMibReturnsPart() t_CKey const &f_Value() const & noexcept { return mp_Key; }
};
struct CUndeclared { int mp_Key; int const &f_Value() const & noexcept { return mp_Key; } };
template <typename t_CNode>
struct TCTree
{
	DMibReturnsPart() t_CNode const *f_FindEqual(int _Key) const;
};
template <typename t_CNode, typename t_CKey>
struct TCLookup
{
	TCTree<t_CNode> mp_Tree;
	DMibReturnsPart() t_CKey const *f_FindEqual(int _Key) const
	{
		t_CNode const *pData = mp_Tree.f_FindEqual(_Key);
		if (pData)
			return &pData->f_Value();
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'f_FindEqual' is declared to return a part of what it is given (DMibReturnsPart), but{{.*}}
		return nullptr;
	}
};
template struct TCLookup<TCNode<int, int>, int>; // C
template struct TCLookup<TCNode<int, CMapSet>, int>; // C: the set's node declares it
template struct TCLookup<CUndeclared, int>; // W: not declared
