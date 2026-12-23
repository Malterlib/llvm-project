// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A shared owner kept beside a pointer keeps it alive only while it is proven to still own the object the pointer was taken
// from: nothing gives the owner another object between (an assignment, a move from it, a member function that isn't an
// accessor or const, a reference that can change it, by any name), and only where the value was taken from the object or a part
// of it by value (mal250-owner-beside-part). "limit": silent as at the pushed head (what a pointer member or a buffer holds
// designates something the check doesn't know to be owned; the other ways an owner leaves). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
using NMib::NFunction::TCFunction;
using NMib::NStorage::TCSharedPointer;
namespace NQ {
struct CConn { int m_V = 0; }; struct CStorage { CConn m_e[4]; CConn m_One; };
template <typename t> struct TCVector { TCVector(); TCVector(TCVector &&); ~TCVector(); DMibReturnsPart() t &f_Insert(); void f_Clear(); t *mp_p; };
struct CWrapV { DMibReturnsPart() CConn &f_Add() { return m_v.f_Insert(); } DMibReturnsPart() CConn &f_Mine() { return m_Own; } TCVector<CConn> m_v; CConn m_Own; }; struct CBasePart { CConn m_InBase; CWrapV m_BV; };
struct CState : CBasePart { CWrapV m_V; CConn m_One; CConn m_Array[4]; CConn m_Array2[2][2]; CConn *m_pRaw = nullptr; CConn *m_apRaw[2] = {}; CConn &m_rRef; union { CConn m_UA; int m_UB; }; TCSharedPointer<CStorage> m_pSh; CConn *f_Raw(); }; DMibReturnsNew TCSharedPointer<CState> fg_Make();
struct CInfo { TCFunction<TCFuture<int> (int)> m_f; CConn *m_p = nullptr; TCSharedPointer<CState> m_pS; TCSharedPointer<CState const> m_pSC; }; extern bool g_b; void fg_Set(CConn *&_p); void fg_TakeS(TCSharedPointer<CState> &&_p); inline TCSharedPointer<CState> g_pS; inline CConn *g_p;
#define MK TCSharedPointer<CState> pS = fg_Make();
#define KEEP o.m_f = [pS, p](int) -> TCFuture<int> { co_return p->m_V; };
// how the value is written
void h01(CInfo &o) { MK CConn *p = &pS->m_One; if (g_b) p = &pS->m_V.f_Add(); KEEP } // W a branch
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void h02(CInfo &o) { MK CConn *p = &pS->m_One; if (g_b) p = &pS->m_Array[1]; KEEP } // C both by value
void h03(CInfo &o) { MK CConn *&r = pS->m_pRaw; CConn *p = r; KEEP } // limit: silent as at the pushed head (what a pointer member designates, by a reference to the slot)
void h04(CInfo &o) { MK CConn *const &r = pS->m_pRaw; CConn *p = r; KEEP } // limit: silent as at the pushed head (the same to const)
void h05(CInfo &o) { MK auto &r = pS->m_apRaw[1]; CConn *p = r; KEEP } // limit: silent as at the pushed head (an element of an array of pointers)
void h06(CInfo &o) { MK CConn *p = pS->m_pRaw; KEEP } // limit: silent as at the pushed head (directly)
void h07(CInfo &o) { MK CConn *p = pS->m_apRaw[1]; KEEP } // limit: silent as at the pushed head
void h08(CInfo &o) { MK CConn *p = &pS->m_rRef; KEEP } // limit: silent as at the pushed head (what a reference member refers to)
void h09(CInfo &o) { MK CConn *p = &pS->m_One; pS = fg_Make(); KEEP } // W the owner owns another object now
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void h10(CInfo &o) { MK CConn *p = &pS->m_One; if (g_b) pS = fg_Make(); KEEP } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void h11(CInfo &o) { MK CConn *p = &pS->m_One; auto &r = pS; r = fg_Make(); KEEP } // W by another name
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void h12(CInfo &o) { MK pS = fg_Make(); CConn *p = &pS->m_One; KEEP } // C refilled before
void h13(CInfo &o) { MK CConn *p = &pS->m_Array[1] + 1; KEEP } // C a neighbour by value
void h14(CInfo &o) { MK CConn *p = pS->m_Array2[1]; ++p; KEEP } // C
void h15(CInfo &o) { MK CConn *p = pS->m_V.m_v.mp_p + 1; KEEP } // limit: silent as at the pushed head (a step in a buffer)
void h16(CInfo &o) { MK auto &v = pS->m_V.m_v; CConn *p = &v.f_Insert(); KEEP } // W an element of a by-value container by a reference to it
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void h17(CInfo &o) { MK CConn *p = &pS->m_BV.f_Add(); KEEP } // W in a base
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void h18(CInfo &o) { MK CConn *p = &static_cast<CBasePart &>(*pS).m_InBase; KEEP } // C
void h19(CInfo &o) { MK CConn *p = &pS->m_UA; KEEP } // C a union's member
void h20(CInfo &o) { MK CConn *p = &pS->m_V.f_Mine(); KEEP } // W an accessor says nothing about place (R77)
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void h21(CInfo &o) { MK CConn *p = pS->f_Raw(); KEEP } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void h22(CInfo &o) { MK CConn *p = &pS->m_pSh->m_One; KEEP } // W what another owner in it owns
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void h23(CInfo &o) { MK CConn *p = &pS->m_One; fg_Set(p); KEEP } // W given away
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void h24(CInfo &o) { MK CConn *p = &pS->m_One; auto l = [&] { p = &pS->m_V.f_Add(); }; l(); KEEP } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgumen{{.*}}
void h25(CInfo &o) { MK auto *q = reinterpret_cast<CConn **>(&pS->m_pRaw); CConn *p = *q; KEEP } // limit: silent as at the pushed head (a cast and a load)
void h26(CInfo &o) { MK CConn *p = reinterpret_cast<CConn *>(&pS->m_Array); KEEP } // C bytes of a part
void h27(CInfo &o) { MK CConn *p; for (int i = 0; i < 2; ++i) { if (i) KEEP p = &pS->m_V.f_Add(); } } // W a round
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void h28(CInfo &o) { MK auto &[a, b] = pS->m_V; o.m_f = [pS, p = &b](int) -> TCFuture<int> { co_return p->m_V; }; } // W a false report left, at the pushed head too (a binding of a by-value member)
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void h29(CInfo &o) { MK CConn *p = (g_b ? &pS->m_One : pS->m_pRaw); KEEP } // W one arm
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void h30(CInfo &o) { MK CConn &r = pS->m_One; o.m_f = [pS, &r](int) -> TCFuture<int> { co_return r.m_V; }; } // C a reference to a part
void h31(CInfo &o) { MK CConn &r = pS->m_V.f_Add(); o.m_f = [pS, &r](int) -> TCFuture<int> { co_return r.m_V; }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
// the other ways an owner leaves
void w01(CInfo &o) { MK CConn *p = &pS->m_V.f_Add(); o.m_f = [pS = fg_Move(pS), p](int) -> TCFuture<int> { co_return p->m_V; }; } // limit: silent as at the pushed head (moved into the capture)
void w02(CInfo &o) { MK CConn *p = &pS->m_One; o.m_f = [pS = fg_Move(pS), p](int) -> TCFuture<int> { co_return p->m_V; }; } // C
void w03(CInfo &o) { MK CConn *p = &pS->m_V.f_Add(); o.m_f = [pT = pS, p](int) -> TCFuture<int> { co_return p->m_V; }; } // W an init capture's copy
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void w04(CInfo &o) { MK o.m_p = &pS->m_V.f_Add(); o.m_pS = pS; } // limit: silent as at the pushed head (assigned beside)
void w05(CInfo &o) { MK o.m_p = &pS->m_One; o.m_pS = pS; } // C
void w06(CInfo &o) { MK o.m_p = &pS->m_V.f_Add(); o.m_pS = fg_Move(pS); } // limit: silent as at the pushed head (moved beside)
void w07(CInfo &o) { MK o.m_p = &pS->m_V.f_Add(); fg_TakeS(fg_Move(pS)); } // limit: silent as at the pushed head (moved into a call)
TCSharedPointer<CState> w08(CInfo &o) { MK o.m_p = &pS->m_V.f_Add(); return pS; } // limit: silent as at the pushed head (returned)
TCSharedPointer<CState> w09(CInfo &o) { MK o.m_p = &pS->m_One; return pS; } // C
void w10(CInfo &o) { MK o.m_p = &pS->m_V.f_Add(); o.m_pSC = pS.f_ShareAsConst(); } // W a share
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'pS' ends with its scope, but what a call gives back of it by its declaration (a para{{.*}}
void w11(CInfo &o) { MK o.m_p = pS->m_pRaw; o.m_pS = pS; } // C a raw pointer's: nothing says that the object ends it
void w12(CInfo &o) { MK CConn *p = &pS->m_V.f_Add(); o.m_f = [&o, pS, p](int) -> TCFuture<int> { co_return p->m_V; }; g_pS = pS; } // limit: silent as at the pushed head (a second copy that leaves plainly)
void w13(CInfo &o) { MK CConn *p = &pS->m_V.f_Add(); KEEP; fg_TakeS(fg_Move(pS)); } // limit: silent as at the pushed head (the owner itself is moved on after)
}
