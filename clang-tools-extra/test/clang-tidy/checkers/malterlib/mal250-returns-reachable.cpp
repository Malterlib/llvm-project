// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibReturnsReachable(): what the function returns is REACHABLE from what it is given (a parameter, or of a member
// function the object it is called on), through any members, raw pointers and references included: valid while the
// argument is. For lifetime only, never a part. In the callee each return is null, has static storage, is reached from
// a source declared so by any chain of members and dereferences, also through a call whose declaration gives a part of
// or what is reachable from what is itself reached; beside DMibReturnsPart() each return is answered by one of the
// declarations. At the caller (KeptConstParameters) its result designates the argument as a DMibReturnsPart() result
// does. No part notion reads it: a DMibReturnsPart() function returning what is only reachable "may not be", and the
// own object isn't credited through it. W: reported in both runs unless marked KEPT; C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
// The build system's shape: a type, or a user type found through a context's reference member and the parent links.
struct CType { CType const *m_pUser = nullptr; int m_V = 0; };
struct CUserType { CType m_Type; };
struct CEntity { CEntity *m_pParent = nullptr; CUserType m_Types[4]; DMibReturnsPart() CUserType const *f_Find(int _i) const { return &m_Types[_i & 3]; } };
struct CEvalContext { CEntity &m_Context; };
CUserType const *fg_GetUserType(DMibReturnsReachable() CEvalContext &_Context, int _i) { for (auto *pEntity = &_Context.m_Context; pEntity; pEntity = pEntity->m_pParent) if (auto *p = pEntity->f_Find(_i)) return p; return nullptr; } // C
CType const *fg_Canonical(DMibReturnsPart() CType const *_pType, DMibReturnsReachable() CEvalContext &_Context) { auto pType = _pType; while (pType->m_pUser) pType = &fg_GetUserType(_Context, pType->m_V)->m_Type; return pType; } // C each source declared
CType const *fg_CanonicalPart(DMibReturnsPart() CType const *_pType, CEvalContext &_Context) { auto pType = _pType; while (pType->m_pUser) pType = &fg_GetUserType(_Context, pType->m_V)->m_Type; return pType; } // W the context isn't declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:202: warning: 'fg_CanonicalPart' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:202: warning: 'fg_CanonicalPart' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
CType const *fg_PartOnly(DMibReturnsPart() CEvalContext &_Context) { return &_Context.m_Context.m_pParent->m_Types[0].m_Type; } // W only reachable, not a part
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:77: warning: 'fg_PartOnly' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:77: warning: 'fg_PartOnly' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
CType const *fg_Default(DMibReturnsReachable() CType const *_pType) { static CType s_Default; if (!_pType) return &s_Default; return _pType->m_pUser; } // C static storage, or reached
CType const *fg_Other(DMibReturnsReachable() CType const *_pType, CType const *_pOther) { return _pOther; } // W not reached from the source
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:98: warning: '_pOther' is given by pointer to const{{.*}}is returned here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:98: warning: 'fg_Other' is declared to return what is reachable from what it is given (DMibReturnsReachable), but what it returns here may not be; return only null, what has static storage, or what is reached through members and pointers from a source declared DMibReturnsReachable() (a parameter, or the object it is called on) [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-3]]:98: warning: 'fg_Other' is declared to return what is reachable from what it is given (DMibReturnsReachable){{.*}}
CType const *fg_Chain(CType const &_Type, DMibReturnsReachable() CEvalContext &_Context) { return fg_Canonical(&_Type, _Context); } // W what the callee gives of _Type isn't declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:99: warning: '_Type' is given by reference to const{{.*}}is returned here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:99: warning: 'fg_Chain' is declared to return what is reachable from what it is given{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-3]]:99: warning: 'fg_Chain' is declared to return what is reachable from what it is given{{.*}}
CType const *fg_ChainDeclared(DMibReturnsPart() CType const &_Type, DMibReturnsReachable() CEvalContext &_Context) { return fg_Canonical(&_Type, _Context); } // C
// The caller: the result designates the arguments for lifetime.
struct CUser
{
	CType const *m_pKept = nullptr;
	void f_Keep(CType const &_Type, CEvalContext &_Context) { m_pKept = fg_Canonical(&_Type, _Context); } // W kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:70: warning: '_Type' is given by reference to const{{.*}}is kept here{{.*}}
	int f_Read(CType const &_Type, CEvalContext &_Context) { return fg_Canonical(&_Type, _Context)->m_V; } // C read in the full expression
};
// The object form.
struct CObject { CEntity *m_pEntity = nullptr; DMibReturnsReachable() CEntity const *f_Entity() const { return m_pEntity->m_pParent; } }; // C
inline CEntity const *g_pEntity = nullptr;
void fg_KeepLocal() { CObject Local; g_pEntity = Local.f_Entity(); } // W the local kept through what is reached from it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:50: warning: 'Local' ends with its scope{{.*}}
int fg_ReadLocal() { CObject Local; return Local.f_Entity() ? 1 : 0; } // C
auto g_fLambda = [](DMibReturnsReachable() CType const *_pType) { return _pType->m_pUser; }; // C a lambda's parameter
// The own object is never credited through it.
struct CApp : CActor
{
	DMibActorPhase(Destroy) void f_DestroyPart() {}
	DMibReturnsPart() CApp *f_SelfPart() { return this; }
	DMibReturnsReachable() CApp *f_SelfReach() { return m_pOther; }
	CApp *m_pOther = nullptr;
	DMibActorPhase(Destroy) void f_Part() { f_SelfPart()->f_DestroyPart(); } // C
	DMibActorPhase(Destroy) void f_Reach() { f_SelfReach()->f_DestroyPart(); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:58: warning: 'f_DestroyPart' runs only in the Destroy phase of its actor, but is used here on another object{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:58: warning: 'f_DestroyPart' runs only in the Destroy phase of its actor, but is used here on another object{{.*}}
};
// Misuses.
DMibReturnsReachable() int *fg_NoObject(); // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:29: warning: 'fg_NoObject' is declared to return what is reachable from the object it is called on (DMibReturnsReachable), but it is called on no object; declare the parameter it is reached from so instead [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:29: warning: 'fg_NoObject' is declared to return what is reachable from the object it is called on{{.*}}
struct CMisplaced { DMibReturnsReachable() int *m_p = nullptr; }; // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:49: warning: 'm_p' is declared with an annotation ('malterlib-returns-reachable') on a declaration kind it isn't for{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:49: warning: 'm_p' is declared with an annotation ('malterlib-returns-reachable') on a declaration kind it isn't for{{.*}}
auto g_fObjectLambda = [] DMibReturnsReachable() (CType const *_pType) { return _pType->m_pUser; }; // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:24: warning: a lambda is declared to return what is reachable from the object it is called on (DMibReturnsReachable), which on a lambda is a misuse{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:24: warning: a lambda is declared to return what is reachable from the object it is called on (DMibReturnsReachable), which on a lambda is a misuse{{.*}}
