// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A shared owner a closure captures beside a pointer keeps it alive only where the pointer points to the shared object itself or
// to a member, base or array element that is part of it BY VALUE (R77). An element of a container member, what a unique owner or a
// pointer member designates, and what any accessor gives (declared DMibReturnsPart() or not: a part by declaration says nothing
// about its place staying) can end while the object lives. So can what is kept beside the owner without being captured by the
// closure that keeps the owner. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
using NMib::NFunction::TCFunction;
using NMib::NStorage::TCSharedPointer;
namespace NQ
{
struct CConn { int m_V = 0; };
struct CStorage { CConn m_e[4]; CConn m_One; };
template <typename t> struct TCVector { TCVector(); TCVector(TCVector &&); ~TCVector(); DMibReturnsPart() t &f_Insert(); void f_Clear(); t *mp_p; };
template <typename t> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); DMibReturnsPart() t *operator -> () const; DMibReturnsPart() t &operator * () const; t *mp_p; };
struct CWrapV { DMibReturnsPart() CConn &f_Add() { return m_v.f_Insert(); } CConn &f_AddU() { return m_v.f_Insert(); } DMibReturnsPart() CConn &f_Unseen(); TCVector<CConn> m_v; };
struct CWrapU { DMibReturnsPart() CConn &f_Get() { return m_p->m_One; } TCUniquePointer<CStorage> m_p; };
struct CBasePart { CConn m_InBase; };
struct CState : CBasePart { CWrapV m_V; CWrapU m_U; CConn m_One; CConn m_Array[4]; CStorage m_Storage; };
DMibReturnsNew TCSharedPointer<CState> fg_Make();
struct CInfo { TCFunction<TCFuture<int> (int)> m_f; CConn *m_p = nullptr; };
void c01(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_V.f_Add(); o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // W an element of a buffer inside a wrapper
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void c02(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_V.f_AddU(); o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // W the same accessor undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:105: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void c03(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_V.m_v.f_Insert(); o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // W the element of the container itself
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void c04(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_U.f_Get(); o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // W what a unique owner in the object holds, by an accessor
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void c05(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_U.m_p->m_One; o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // W the same directly
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void c06(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_One; o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // C a member by value
void c07(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_V.f_Add(); o.m_f = [p](int) -> TCFuture<int> { co_return p->m_V; }; } // W no owner captured
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void c09(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_V.f_Unseen(); o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // W an accessor with no body
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void v1(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_InBase; o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // C a member of a base
void v2(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CBasePart *p = &*pS; o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_InBase.m_V; }; } // C a base of the object
void v3(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_Array[2]; o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // C an array element
void v4(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = pS->m_Storage.m_e + 1; o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // C a step in a member array by value
void v5(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CState *p = pS.f_Get(); o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_One.m_V; }; } // C the object itself
void v6(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); CConn *p = &pS->m_One; p = &pS->m_V.f_Add(); o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // W one of the values isn't by value
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void v7(CInfo &o) { TCSharedPointer<CState> pS = fg_Make(); o.m_p = &pS->m_V.f_Add(); o.m_f = [pS](int) -> TCFuture<int> { co_return 0; }; } // W stored beside, not captured
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
}
