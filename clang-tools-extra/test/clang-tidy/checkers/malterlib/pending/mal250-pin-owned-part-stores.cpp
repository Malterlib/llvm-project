// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml'}}" -- -I %S/../Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// What is stored into a DMibOwnedPart member is what the class may own (R54): null, new storage, what another owner released, a
// part of the same object, or another object's such member that is given another value or ends with it. A class with such a
// member and no DMibSharedPart has its copies deleted or written (R56, B5).
#include "malterlib-actor-phase.h"
struct CNode { int m_V = 0; };
inline CNode g_Node;
DMibFreshStorage CNode *fg_New();
CNode *fg_Find();
struct CGives { DMibReleasesOwned CNode *f_Detach(); CNode *f_Get() const; };
struct COwner
{
	DMibOwnedPart CNode *m_p = nullptr;
	DMibOwnedPart CNode *m_pOther = nullptr;
	DMibOwnedPart CNode *m_ap[2] = {};
	CNode m_Inline;
	COwner() = default;
	COwner(COwner const &) = delete;
	COwner &operator = (COwner const &) = delete;
	~COwner();
	void f_21() { m_p = &g_Node; } // W [6.4.8] a global
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
	void f_22(CNode *_p) { m_p = _p; } // W [6.4.8] an undeclared parameter
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
	void f_23() { m_p = fg_Find(); } // W [6.4.8] what a call gives
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
	void f_24(COwner &_Other) { m_p = _Other.m_p; } // W [6.4.8] two objects would own it
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
	void f_25(CGives &_Gives) { m_p = _Gives.f_Get(); } // W [6.4.8] not released
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
	void f_26(CNode *_p) { m_ap[1] = _p; } // W [6.4.8] an element
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_ap{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_ap{{.*}}
	COwner(int) : m_p(&g_Node) {} // W [6.4.8] a member initializer
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
	void f_27(COwner &_Other, bool _b) { m_p = _Other.m_p; if (_b) _Other.m_p = nullptr; } // W [6.4.8] on one way only
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}m_p{{.*}}
};
struct CImplicitCopy { DMibOwnedPart CNode *m_p = nullptr; ~CImplicitCopy(); }; // W [6.4.8] an implicit copy would own the same thing
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
struct CDefaultedCopy { CDefaultedCopy(CDefaultedCopy const &) = default; CDefaultedCopy &operator = (CDefaultedCopy const &) = delete; DMibOwnedPart CNode *m_p = nullptr; }; // W [6.4.8]
// CHECK-MESSAGES-OFF: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:{{[0-9]+}}: warning: {{.*}}
