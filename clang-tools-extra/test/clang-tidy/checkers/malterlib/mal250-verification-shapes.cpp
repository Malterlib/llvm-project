// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The shapes the framework's containers return, verified by their declarations (DMibReturnsPart(),
// DMibReturnsReachable()): (a) a find-or-insert through a slot parameter: the node walked to, or a NEW node stored into
// the slot (a place reached from the source) before it is returned, which is reachable from that store on; (b) a braced
// AGGREGATE result whose reference and pointer members are bound to parts, by value or through a named local no one
// else names; (c) a view type's part accessor returning what its base's DMibReturnsReachable() accessor gives; (d) the
// object's own accessor called on `this`, a base's or a by-value member's, gives a part of it; (e) a template accessor
// whose returned member is a reference in an instantiation means what the member refers to there: reachable, no
// part for its callers; (f) the declaration on a template member whose result is void in an instantiation means
// nothing there. W: reported in both runs; C: clean.
#include "malterlib-actor-phase.h"
// (a)
struct CLink { CLink *m_pNext = nullptr; DMibReturnsReachable() CLink *f_GetNextP() const { return m_pNext; } };
struct CNode { int m_Key = 0; CLink m_Link; };
DMibUnverified CNode *fg_NodeFromLink(DMibReturnsPart() CLink *_pLink);
CNode *fg_New();
CLink g_Link;
struct CTree
{
	CLink *m_pRoot = nullptr;
	template <typename tf_FOnInsert>
	static CNode *fsp_FindOrInsert(DMibReturnsReachable() CLink *&_pObject, int _Key, tf_FOnInsert &&_fOnInsert) // C
	{
		CLink *pObj = _pObject;
		while (pObj)
		{
			if (fg_NodeFromLink(pObj)->m_Key == _Key)
				return fg_NodeFromLink(pObj);
			pObj = pObj->f_GetNextP();
		}
		CNode *pCreated = _fOnInsert();
		pCreated->m_Link.m_pNext = _pObject;
		_pObject = &pCreated->m_Link;
		return pCreated;
	}
	DMibReturnsReachable() CNode *f_FindOrInsert(int _Key) { return fsp_FindOrInsert(m_pRoot, _Key, [] { return new CNode; }); } // C
};
CNode *fgW1(DMibReturnsReachable() CLink *&_pObject) { CNode *p = fg_New(); return p; } // W never stored
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:84: warning: 'fgW1' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:84: warning: 'fgW1' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
CNode *fgW2(DMibReturnsReachable() CLink *&_pObject) { CNode *p = fg_New(); g_Link.m_pNext = &p->m_Link; return p; } // W stored into static storage, no source
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:113: warning: 'fgW2' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:113: warning: 'fgW2' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
CNode *fgW3(DMibReturnsReachable() CLink *&_pObject, bool _b) { CNode *p = fg_New(); if (_b) _pObject = &p->m_Link; return p; } // W the store is on one way only
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:124: warning: 'fgW3' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:124: warning: 'fgW3' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
CNode *fgW4(DMibReturnsReachable() CLink *&_pObject) { CLink *pObj = _pObject; _pObject = &fg_New()->m_Link; return fg_NodeFromLink(_pObject); } // W the slot holds a value nothing proves
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:117: warning: 'fgW4' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:117: warning: 'fgW4' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
CNode *fgC1(DMibReturnsReachable() CLink *&_pObject) { _pObject = _pObject->f_GetNextP(); return fg_NodeFromLink(_pObject); } // C the slot holds what is reachable
CNode *fgC2(DMibReturnsReachable() CLink *&_pObject) { CNode *p = fg_New(); p->m_Link.m_pNext = _pObject; _pObject = &p->m_Link; return p; } // C
CNode *fgW5(DMibReturnsReachable() CLink *&_pObject) { CNode *p = fg_New(); CNode *p2 = fg_New(); _pObject = &p2->m_Link; return p; } // W another node stored
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:130: warning: 'fgW5' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:130: warning: 'fgW5' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
CNode *fgW6(DMibReturnsReachable() CLink *&_pObject) { CNode *p = fg_New(); _pObject = &p->m_Link; p = fg_New(); return p; } // W changed after the store
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:121: warning: 'fgW6' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:121: warning: 'fgW6' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be{{.*}}
// (b)
struct CResult { int &m_Key; int &m_Value; bool m_bNew; };
struct CPtrs { int *m_pKey; int *m_pValue; int m_N; };
void fg_Fill(CPtrs *_p);
struct CPacked
{
	DMibOwnedPart int *m_pKeys = nullptr;
	DMibOwnedPart int *m_pValues = nullptr;
	DMibReturnsPart() CResult f_Find(int _i) { return {m_pKeys[_i], m_pValues[_i], true}; } // C
	DMibReturnsPart() CResult f_FindLocal(int _i) { CResult Result{m_pKeys[_i], m_pValues[_i], true}; return Result; } // C
	DMibReturnsPart() CPtrs f_Pointers(int _i) { return {&m_pKeys[_i], &m_pValues[_i], 3}; } // C
	DMibReturnsPart() CPtrs f_Assigned(int _i) { CPtrs R{&m_pKeys[_i], nullptr, 3}; R.m_pValue = &m_pValues[_i]; return R; } // C
	DMibReturnsPart() CResult f_Parameter(int &_x) { return {m_pKeys[0], _x, true}; } // W the parameter isn't a part
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:58: warning: 'f_Parameter' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:58: warning: 'f_Parameter' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() CPtrs f_Changed(int _i) { CPtrs R{&m_pKeys[_i], nullptr, 3}; int L = 0; R.m_pValue = &L; return R; } // W changed after
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:116: warning: 'L' ends with its scope, but a view of it{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:116: warning: 'f_Changed' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-3]]:116: warning: 'f_Changed' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() CPtrs f_Taken(int _i) { CPtrs R{&m_pKeys[_i], &m_pValues[_i], 3}; fg_Fill(&R); return R; } // W its address is given away
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:106: warning: 'f_Taken' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:106: warning: 'f_Taken' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() CPtrs f_Other(int _i, int *_pOther) { CPtrs R{&m_pKeys[_i], _pOther, 3}; return R; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:100: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:100: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
};
// (c)
struct CImpBase
{
	DMibOwnedPart char *m_pData = nullptr;
	DMibReturnsPart() char const *f_GetStr() const { return m_pData; }
};
template <typename t_CImp>
struct TCStrX : public t_CImp
{
	using CImp = t_CImp;
	DMibReturnsPart() char const *f_GetStr2() const { return CImp::f_GetStr(); } // C the base is a part of the object
	DMibReturnsPart() char const *f_GetStr3() const { return this->f_GetStr(); } // C
};
template struct TCStrX<CImpBase>;
struct CImpPtr
{
	char const *m_pData = nullptr;
	DMibReturnsReachable() char const *f_GetStr() const { return m_pData; }
};
// A view type (ViewTypes: `*StrPtr`): what the base gives is reachable from the view.
template <typename t_CImp>
struct TCStrPtr : public t_CImp
{
	using CImp = t_CImp;
	DMibReturnsPart() char const *f_GetStr2() const { return CImp::f_GetStr(); } // C
	DMibReturnsPart() char const *f_Other(char const *_pOther) const { return _pOther; } // W a parameter isn't reachable from the view
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:76: warning: '_pOther' is given by pointer to const{{.*}}is returned here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:76: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-3]]:76: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
};
template struct TCStrPtr<CImpPtr>;
// Not a view: the same accessor over a base that only gives what is reachable.
template <typename t_CImp>
struct TCStrOwning : public t_CImp
{
	using CImp = t_CImp;
	DMibReturnsPart() char const *f_GetStr2() const { return CImp::f_GetStr(); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:59: warning: 'f_GetStr2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:59: warning: 'f_GetStr2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
};
template struct TCStrOwning<CImpPtr>;
// (d)
struct CHandleBase { DMibOwnedPart CNode *m_pNode = nullptr; DMibReturnsPart() int &f_Value() { return m_pNode->m_Key; } };
struct CHandle : CHandleBase
{
	DMibOwnedPart CNode *mp_pNode = nullptr;
	CHandleBase m_Sub;
	CNode *m_pPlain = nullptr;
	DMibReturnsPart() int &operator * () { return f_Value(); } // C the base's accessor
	DMibReturnsPart() int &f_Sub() { return m_Sub.f_Value(); } // C a by-value member's
	DMibReturnsPart() int &f_Own() { return mp_pNode->m_Key; } // C
	DMibReturnsPart() int &f_Twice() { return f_Own(); } // C the object's own
	DMibReturnsPart() int &f_Other(CHandleBase &_Other) { return _Other.f_Value(); } // W another object's
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:63: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:63: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() int &f_Plain() { return m_pPlain->m_Key; } // W the member isn't declared DMibOwnedPart
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:44: warning: 'f_Plain' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:44: warning: 'f_Plain' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
};
struct CHandlePtr { CHandleBase *m_pBase = nullptr; DMibReturnsPart() int &f_Ptr() { return m_pBase->f_Value(); } }; // W not by value
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:93: warning: 'f_Ptr' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:93: warning: 'f_Ptr' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// (e)
template <typename t_CValue>
struct TCMapNode
{
	t_CValue mp_Value;
	CNode *m_pPlain = nullptr;
	int m_Own = 0;
	DMibReturnsPart() t_CValue &f_Value() & noexcept { return mp_Value; } // C what the reference member refers to there
	DMibReturnsPart() int &f_Own() & noexcept { return m_Own; } // C
	DMibReturnsPart() int *f_Plain() & noexcept { return &m_pPlain->m_Key; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:55: warning: 'f_Plain' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:55: warning: 'f_Plain' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
};
int g_X = 0;
void fg_UseNodes()
{
	TCMapNode<int const &> Reference{g_X};
	TCMapNode<int> Value{1};
	(void)Reference.f_Value();
	(void)Value.f_Value();
	(void)Reference.f_Own();
	(void)Reference.f_Plain();
}
// The caller of the reference instantiation gets the lifetime designation only: no part is credited through it.
struct CNodeKeeper
{
	TCMapNode<int const &> m_Node{g_X};
	DMibReturnsPart() int const &f_Through() { return m_Node.f_Value(); } // W only reachable
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:52: warning: 'f_Through' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:52: warning: 'f_Through' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
};
// (f)
template <typename t_CType>
struct TCOptional
{
	DMibReturnsPart() t_CType f_Get() const noexcept; // C void in an instantiation: nothing
	DMibReturnsReachable() t_CType f_Reach() const noexcept; // C
	int m_Value = 0;
};
template struct TCOptional<void>;
struct CWrittenVoid { DMibReturnsPart() void f_Get(); }; // W written void
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:46: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'void', which can't refer to anything{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:46: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but it returns 'void', which can't refer to anything{{.*}}
