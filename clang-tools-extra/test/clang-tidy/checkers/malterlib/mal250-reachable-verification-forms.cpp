// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The verification of DMibReturnsPart() and DMibReturnsReachable(): (p35) a result written through `TCRemoveReference<T> *`
// of a parameter an instantiation binds to a reference is what the stored reference refers to, read as reachable, so the
// one declaration is true of every instantiation; (p40) what a member function that declares nowhere what its result comes
// from gives, called on the source, is reachable from it; (p43) a pointer the source holds, reached through a forwarding
// reference (`*(*_pToRet)`), and a local pointer given to such a function returns what it points to reaches, not the local;
// (p44) a cast from a pointer to void gives the same object. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
namespace NTraits
{
	template <typename t_CType> struct TCRemoveRef { using CType = t_CType; };
	template <typename t_CType> struct TCRemoveRef<t_CType &> { using CType = t_CType; };
}
template <typename t_CType>
using TCRemoveReference = typename NTraits::TCRemoveRef<t_CType>::CType;
// p35: a map of references.
template <typename t_CKey, typename t_CValue>
struct TCMapModel
{
	using CUserData = TCRemoveReference<t_CValue>;
	DMibReturnsPart() CUserData *f_FindEqual(t_CKey const &_Key)
	{
		return &m_Node.m_Value;
	}
	struct CNode { CUserData m_Value; };
	CNode m_Node;
};
int const *fg_P35Ref(TCMapModel<int, int const &> &o_Map) { return o_Map.f_FindEqual(1); } // C: reachable from the map, not a part
int *fg_P35Int(TCMapModel<int, int> &o_Map) { return o_Map.f_FindEqual(1); } // C
// p35, written as the real map writes it: the value type is named through a trait (`typename TCMapUserData<K, V>::CType`), the
// result type is an alias of the class that removes the reference, the node's member gives a reference to its value, and the
// lookup returns the address of what the node's member gives.
template <typename t_CKey, typename t_CValue>
struct TCMapUserData { using CType = t_CValue; };
template <typename t_CKey, typename t_CValue>
struct TCMapNodeReal
{
	using CUserData = TCRemoveReference<typename TCMapUserData<t_CKey, t_CValue>::CType>;
	DMibReturnsPart() CUserData &f_Value() { return m_Value; }
	t_CValue m_Value;
};
template <typename t_CKey, typename t_CValue>
struct TCMapReal
{
	using CUserData = TCRemoveReference<typename TCMapUserData<t_CKey, t_CValue>::CType>;
	using CNode = TCMapNodeReal<t_CKey, t_CValue>;
	struct CTree { DMibReturnsPart() CNode *f_FindEqual(t_CKey const &_Key); };
	DMibReturnsPart() CUserData *f_FindEqual(t_CKey const &_Key)
	{
		CNode *pData = mp_Tree.f_FindEqual(_Key);
		if (pData)
			return &pData->f_Value();
		return nullptr;
	}
	CTree mp_Tree;
};
int const *fg_P35RealRef(TCMapReal<int, int const &> &o_Map) { return o_Map.f_FindEqual(1); } // C: reachable, not a part
int *fg_P35RealInt(TCMapReal<int, int> &o_Map) { return o_Map.f_FindEqual(1); } // C
// p40: an external library's accessor.
struct CNode
{
	CNode const *FirstChild() const;
	CNode const *NextSibling() const;
};
CNode const *fg_Iterate(DMibReturnsReachable() CNode const *_pNode, DMibReturnsReachable() CNode const *_pLastIter)
{
	if (!_pLastIter)
		return _pNode->FirstChild(); // C: what an undeclared member function of the source gives
	return _pLastIter->NextSibling(); // C
}
CNode const *fg_Other(DMibReturnsReachable() CNode const *_pNode, CNode const *_pOther)
{
	(void)_pNode;
	return _pOther->FirstChild(); // W: of an object that is no source
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: '_pOther' is given by pointer to const, which callers trust not to be kept beyond the{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:9: warning: 'fg_Other' is declared to return what is reachable from what it is given (DMibReturns{{.*}}
}
// p43: through pointers the source holds.
template <typename tf_CType1>
int &fg_Value(DMibReturnsReachable() tf_CType1 &&_pToRet)
{
	return *(*_pToRet); // C
}
int *fg_Held(DMibReturnsReachable() int **_pp) { return *_pp; } // C
inline int *g_pGlobal;
int *fg_Global(DMibReturnsReachable() int **_pp) { (void)_pp; return g_pGlobal; } // W: not reached from the source
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'fg_Global' is declared to return what is reachable from what it is given (DMibReturn{{.*}}
struct CVariant
{
	int &f_GetAs()
	{
		int **pRet = (int **)m_Storage;
		return fg_Value(pRet); // C: reachable from what the local pointer points to
	}
	int &f_GetLocal()
	{
		int Local = 0;
		int *pLocal = &Local;
		int **pRet = &pLocal;
		return fg_Value(pRet); // W: what it points to is a local
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'pLocal' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	}
	alignas(8) unsigned char m_Storage[8];
};
// p44: from void.
struct CContext { int m_Value; };
CContext const *fg_Context(DMibReturnsPart() void const *_pContext)
{
	return static_cast<CContext const *>(_pContext); // C: void carries no type, the address is what was given
}
CContext const *fg_ContextFromObject(DMibReturnsPart() int const *_pContext)
{
	return reinterpret_cast<CContext const *>(_pContext); // W: another type's bytes
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_ContextFromObject' is declared to return a part of what it is given (DMibReturnsP{{.*}}
}
