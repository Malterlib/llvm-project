// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// "Captured beside" means by the SAME closure (R77): a copy of the owner excuses a kept pointer into the object's by-value parts
// only where the one closure that captures the pointer captures the owner too, and that owner still owns what the pointer was
// taken from. A pointer stored anywhere else, beside a capture made on one way only or of another object, or beside a share a
// call takes, is reported as at the pushed head; a few correct programs are reported with it (known false). W: reported, C:
// clean. "limit": silent as at the pushed head.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
using NMib::NFunction::TCFunction;
using NMib::NStorage::TCSharedPointer;
namespace NB {
struct CConn { int m_V = 0; }; struct CState { CConn m_One; }; DMibReturnsNew TCSharedPointer<CState> fg_Make(); struct CInfo { TCFunction<TCFuture<int> (int)> m_f; CConn *m_p = nullptr; }; extern bool g_b; inline CConn *g_p;
#define CAP [pS](int) -> TCFuture<int> { co_return 0; }
void k01(CInfo &o) { auto pS = fg_Make(); o.m_f = CAP; o.m_p = &pS->m_One; } // W known false, as at the pushed head: the pointer is not captured by the closure that captures the owner (both of one object)
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k02(CInfo &o) { auto pS = fg_Make(); o.m_f = CAP; pS = fg_Make(); o.m_p = &pS->m_One; } // W the capture keeps the old object, the pointer is into the new one
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k03(CInfo &o) { auto pS = fg_Make(); if (g_b) o.m_f = CAP; o.m_p = &pS->m_One; } // W captured on one way only (R38)
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k04(CInfo &o) { auto pS = fg_Make(); o.m_p = &pS->m_One; if (g_b) return; o.m_f = CAP; } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k05(CInfo &o) { auto pS = fg_Make(); { auto f = CAP; (void)f; } o.m_p = &pS->m_One; } // W captured by a closure that ends here
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k06(CInfo &o) { auto pS = fg_Make(); o.m_p = &pS->m_One; pS = fg_Make(); o.m_f = CAP; } // W given another after
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k07(CInfo &o) { auto pS = fg_Make(); o.m_p = &pS->m_One; o.m_f = CAP; o.m_f = nullptr; } // W the closure is dropped again
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k08(CInfo &o) { auto pS = fg_Make(); o.m_p = &pS->m_One; o.m_f = CAP; auto pT = pS; (void)pT; } // W known false, as at the pushed head: the pointer is not captured by the closure that captures the owner (copied too)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k09(CInfo &o) { auto pS = fg_Make(); pS->m_One.m_V = 1; o.m_p = &pS->m_One; o.m_f = CAP; } // W known false, as at the pushed head: the pointer is not captured by the closure that captures the owner (read and used)
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void k10(CInfo &o) { auto pS = fg_Make(); auto l = [&] { pS->m_One.m_V = 1; }; l(); o.m_p = &pS->m_One; o.m_f = CAP; } // W known false, as at the pushed head (used by reference in a closure: conservative)
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
}
#undef CAP
namespace NC {
struct CConn { int m_V = 0; }; struct CState { CConn m_One; }; DMibReturnsNew TCSharedPointer<CState> fg_Make(); struct CInfo { TCFunction<TCFuture<int> (int)> m_f; CConn *m_p = nullptr; TCSharedPointer<CState> m_pS; TCSharedPointer<CState const> m_pSC; }; extern bool g_b;
#define CAPP [pS, p](int) -> TCFuture<int> { co_return p->m_V; }
#define CAP [pS](int) -> TCFuture<int> { co_return 0; }
void m01(CInfo &o) { auto pS = fg_Make(); auto *p = &pS->m_One; if (g_b) o.m_f = CAPP; } // C both captured together, or neither
void m02(CInfo &o) { auto pS = fg_Make(); auto *p = &pS->m_One; o.m_p = p; if (g_b) o.m_f = CAPP; } // W the plain store isn't covered on the other way
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void m03(CInfo &o) { auto pS = fg_Make(); if (g_b) { o.m_f = CAP; o.m_p = &pS->m_One; } } // W known false, as at the pushed head: the pointer is not captured by the closure that captures the owner (together)
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void m04(CInfo &o) { auto pS = fg_Make(); o.m_p = &pS->m_One; if (g_b) o.m_f = CAP; else o.m_pSC = pS.f_ShareAsConst(); } // W known false, as at the pushed head: the pointer is not captured by the closure that captures the owner (both ways)
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void m05(CInfo &o) { auto pS = fg_Make(); if (g_b) o.m_pSC = pS.f_ShareAsConst(); o.m_p = &pS->m_One; } // W the share on one way
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
void m06(CInfo &o) { auto pS = fg_Make(); if (g_b) o.m_pS = pS; o.m_p = &pS->m_One; } // limit: silent as at the pushed head (a plain copy on one way)
void m07(CInfo &o) { auto pS = fg_Make(); for (int i = 0; i < 2; ++i) { o.m_p = &pS->m_One; if (i) o.m_f = CAP; } } // W by a round
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'pS' ends with its scope, but a view of it (its address, a reference to it or to a pa{{.*}}
}
