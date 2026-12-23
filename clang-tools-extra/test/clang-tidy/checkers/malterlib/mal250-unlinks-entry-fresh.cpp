// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// A parameter that is an entry another function links (a function declared DMibUnlinksEntry) must itself be declared so,
// because what it is given may be in a list. Where nothing it designates can be in a list it needn't: (1) the object a
// placement new makes at the address the parameter holds, before the link on every way to it (a fresh node is in no list);
// (2) the parameter of a closure called in place (part of its maker), every call of which gives a local object of the
// maker (by value) or its address. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
inline void *operator new(unsigned long, void *_p) noexcept { return _p; }
struct CNode
{
	CNode *m_pNext = nullptr;
	int m_Value = 0;
};
struct DMibIntrusiveCollection CList
{
	void f_Insert(DMibUnlinksEntry CNode *_pNode);
};
template <typename tf_FOnAlloc>
void fg_AllocBatch(DMibRunsGivenFunctionInPlace tf_FOnAlloc &&_fOnAlloc)
{
	alignas(CNode) static unsigned char s_Buffer[sizeof(CNode)];
	_fOnAlloc((void *)s_Buffer);
}
void fc1(CList &o_List)
{
	fg_AllocBatch([&](void *_pAlloc) -> bool
		{
			auto pData = (CNode *)_pAlloc;
			new((void *)pData) CNode();
			o_List.f_Insert(pData); // C: a node made here
			return true;
		});
}
void fc1b(CList &o_List, CNode *_pNode)
{
	new((void *)_pNode) CNode();
	o_List.f_Insert(_pNode); // C: made at the address it holds first
}
void fc1c(CList &o_List, CNode *_pNode, bool _bMake)
{
	if (_bMake)
		new((void *)_pNode) CNode();
	o_List.f_Insert(_pNode); // W: made on one way only
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_pNode' is given to what unlinks it; declare it DMibUnlinksEntry so that callers give only entries they may remove (names rule N1a)
}
void fc1d(CList &o_List, CNode *_pNode)
{
	o_List.f_Insert(_pNode); // W: made after it is linked
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_pNode' is given to what unlinks it; declare it DMibUnlinksEntry so that callers give only entries they may remove (names rule N1a)
	new((void *)_pNode) CNode();
}
void fc2()
{
	CList List;
	CNode Node1;
	CNode Node2;
	auto fInsert = [&](CNode &_Node)
		{
			List.f_Insert(&_Node); // C: every call gives a local in no list
		};
	fInsert(Node1);
	fInsert(Node2);
}
void fc2b(CNode &_Other)
{
	CList List;
	CNode Node1;
	auto fInsert = [&](CNode &_Node)
		{
			List.f_Insert(&_Node); // W: one call gives what the caller gives
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_Other' is given to what unlinks it; declare it DMibUnlinksEntry so that callers give only entries they may remove (names rule N1a) [malter{{.*}}
		};
	fInsert(Node1);
	fInsert(_Other);
}
