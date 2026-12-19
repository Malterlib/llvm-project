// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibOwnedPart on a pointer member (or an array of pointers): what it points to belongs to the object and is a part of
// it for every rule, reached on through such members of what was reached. DMibUnverified on a function: its
// declarations are taken as given, its body isn't verified against them; its callers are, so the accessors above the
// framework's primitives verify by composition. The five primitive forms: a cast past a header, a tagged link, an
// integer link, container_of, placement storage. W: reported in both runs unless marked KEPT; C: clean.
#include "malterlib-actor-phase.h"
typedef unsigned long umint;
typedef unsigned char uint8;

// (1) A cast past a header (the vector's block).
struct CBlock { umint m_nElements = 0; DMibUnverified DMibReturnsPart() int *f_GetData() { return (int *)(this + 1); } }; // C unverified
struct CBlockVerified { umint m_nElements = 0; DMibReturnsPart() int *f_GetData() { return (int *)(this + 1); } }; // W without DMibUnverified its body is verified
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:92: warning: 'f_GetData' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:92: warning: 'f_GetData' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
struct CBlockUndeclared { umint m_nElements = 0; DMibUnverified int *f_GetData() { return (int *)(this + 1); } }; // C nothing declared, nothing verified
struct CVec { DMibOwnedPart CBlock *m_pData = nullptr; DMibReturnsPart() int &operator [] (umint _i) { return m_pData->f_GetData()[_i]; } }; // C
struct CVecRaw { CBlock *m_pData = nullptr; DMibReturnsPart() int &operator [] (umint _i) { return m_pData->f_GetData()[_i]; } }; // W the member isn't declared DMibOwnedPart
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:100: warning: 'operator[]' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:100: warning: 'operator[]' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
struct CVecUndeclared { DMibOwnedPart CBlockUndeclared *m_pData = nullptr; DMibReturnsPart() int &operator [] (umint _i) { return m_pData->f_GetData()[_i]; } }; // W the primitive declares no part
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:131: warning: 'operator[]' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:131: warning: 'operator[]' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
struct CArray { DMibOwnedPart int *m_pArray = nullptr; int *m_pOther = nullptr; DMibReturnsPart() int &f_At(umint _i) { return m_pArray[_i]; } DMibReturnsPart() int &f_Other(umint _i) { return m_pOther[_i]; } }; // C a buffer by index; W an undeclared pointer member of the same class
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:194: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:194: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}

// (2) A tagged link and (4) container_of: a tree lookup walking links.
struct CLink { DMibOwnedPart CLink *m_pLeft = nullptr; DMibOwnedPart CLink *m_pRight = nullptr; };
struct CNode { int m_Key = 0; CLink m_Link; };
struct CTree
{
	DMibUnverified static CLink *fs_GetPtr(DMibReturnsPart() CLink const *_pSrc) { return (CLink *)((umint)_pSrc & ~umint(1)); } // C
	DMibUnverified static CNode *fs_NodeFromLink(DMibReturnsPart() CLink *_pLink) { return (CNode *)(((uint8 *)_pLink) - __builtin_offsetof(CNode, m_Link)); } // C
	static CLink *fs_GetPtrVerified(DMibReturnsPart() CLink const *_pSrc) { return (CLink *)((umint)_pSrc & ~umint(1)); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:81: warning: 'fs_GetPtrVerified' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:81: warning: 'fs_GetPtrVerified' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	static CNode *fs_NodeFromLinkVerified(DMibReturnsPart() CLink *_pLink) { return (CNode *)(((uint8 *)_pLink) - __builtin_offsetof(CNode, m_Link)); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:82: warning: 'fs_NodeFromLinkVerified' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:82: warning: 'fs_NodeFromLinkVerified' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibUnverified static CNode *fs_NodeFromLinkUndeclared(CLink *_pLink) { return (CNode *)(((uint8 *)_pLink) - __builtin_offsetof(CNode, m_Link)); }
	DMibReturnsPart() CNode *f_Find(int _Key) const { CLink *pLink = fs_GetPtr(m_pRoot); while (pLink) { CNode *pNode = fs_NodeFromLink(pLink); if (pNode->m_Key == _Key) return pNode; pLink = fs_GetPtr(_Key < pNode->m_Key ? pLink->m_pLeft : pLink->m_pRight); } return nullptr; } // C
	DMibReturnsPart() CNode *f_First() const { return fs_NodeFromLinkUndeclared(fs_GetPtr(m_pRoot)); } // W container_of declares nothing
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:52: warning: 'f_First' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:52: warning: 'f_First' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() CLink *f_Other() const { return m_pOther; } // W an undeclared pointer member
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:52: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:52: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibOwnedPart CLink *m_pRoot = nullptr;
	CLink *m_pOther = nullptr;
};

// (3) An integer link (the list's getters).
struct CItem
{
	DMibUnverified DMibReturnsPart() CItem *f_GetNext() const { return (CItem *)(m_NextPtr & ~umint(1)); } // C
	DMibReturnsPart() CItem *f_GetNextVerified() const { return (CItem *)(m_NextPtr & ~umint(1)); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:62: warning: 'f_GetNextVerified' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:62: warning: 'f_GetNextVerified' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() CItem *f_Second() const { return f_GetNext()->f_GetNext(); } // C composed
	umint m_NextPtr = 0;
};

// (5) Placement storage (the variant).
struct CVariant
{
	DMibUnverified DMibReturnsPart() int &f_GetAs() { return *(int *)m_Storage; } // C
	DMibReturnsPart() int &f_GetAsVerified() { return *(int *)m_Storage; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:52: warning: 'f_GetAsVerified' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:52: warning: 'f_GetAsVerified' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() int &f_Value() { return f_GetAs(); } // C
	alignas(int) unsigned char m_Storage[sizeof(int)];
};

// The kept rule's parts (h): what a member declared DMibOwnedPart points to is a part of the parameter.
inline int const *g_pInt = nullptr;
void k1(CArray const &_Array) { g_pInt = _Array.m_pArray; } // W KEPT: the buffer is a part of _Array
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:42: warning: '_Array' is given by reference to const{{.*}}is kept here{{.*}}
void k2(CArray const &_Array) { g_pInt = _Array.m_pOther; } // C what an undeclared pointer member points to isn't
// Its callers are checked against its declarations: a local's part kept through the unverified primitive.
inline CNode const *g_pNode = nullptr;
void k3() { CLink Local; g_pNode = CTree::fs_NodeFromLink(&Local); } // W KEPT
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:36: warning: 'Local' ends with its scope{{.*}}
// In its body the callee side of the kept rule is not verified (its own parameters), but its locals are.
inline CLink const *g_pLink = nullptr;
DMibUnverified CLink const *fg_Unverified(CLink const &_Link) { g_pLink = &_Link; CLink Local; g_pNode = CTree::fs_NodeFromLink(&Local); return &_Link; } // W KEPT the local only
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:106: warning: 'Local' ends with its scope{{.*}}
CLink const *fg_Verified(CLink const &_Link) { g_pLink = &_Link; return &_Link; } // W KEPT its own parameter, kept and returned
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:58: warning: '_Link' is given by reference to const{{.*}}is kept here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:73: warning: '_Link' is given by reference to const{{.*}}is returned here{{.*}}

// The misuses.
DMibOwnedPart int g_Misplaced = 0; // W misplaced
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:19: warning: 'g_Misplaced' is declared with an annotation ('malterlib-owned-part') on a declaration kind it isn't for{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:19: warning: 'g_Misplaced' is declared with an annotation ('malterlib-owned-part') on a declaration kind it isn't for{{.*}}
struct CMisuse { DMibOwnedPart int m_Value = 0; DMibOwnedPart int *m_Pointers[2] = {}; }; // W not a pointer; C an array of pointers
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:36: warning: 'm_Value' is declared DMibOwnedPart, but it is 'int', not a pointer or an array of pointers, which is a misuse{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:36: warning: 'm_Value' is declared DMibOwnedPart, but it is 'int', not a pointer or an array of pointers, which is a misuse{{.*}}
struct CMisplacedUnverified { DMibUnverified int *m_p = nullptr; }; // W misplaced
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: 'm_p' is declared with an annotation ('malterlib-unverified') on a declaration kind it isn't for{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:51: warning: 'm_p' is declared with an annotation ('malterlib-unverified') on a declaration kind it isn't for{{.*}}
