// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Fix list 14 item 1 (reviews/audit-sixth-2 A-F1): the sixth rule runs the engine only in functions whose code can
// change a fixed member; the code written in a TYPE counts (an array of variable length's size, in a declaration, a
// typedef, an alias, a pointer to one). Such a function is not analysed (a variably modified type): it is warned,
// never silently out of scope.

#include "malterlib-actor-phase.h"

struct CActorS;
inline CActorS *g_pActorS;
struct CActorS : CActor
{
	DMibSetInConstructor int m_Set = 0;
	int const m_Const = 0;
	void f_VLA() { char Buf[(m_Set = 4)]; (void)Buf; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'f_VLA' is not analysed by the malterlib checks because it u{{.*}}
	void f_VLATypedef() { typedef char T[(m_Set = 4)]; T b; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'f_VLATypedef' is not analysed by the malterlib checks becau{{.*}}
	void f_VLAUsing() { using T = char[(m_Set = 4)]; T b; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'f_VLAUsing' is not analysed by the malterlib checks because{{.*}}
	void f_VLAConst() { char b[(*const_cast<int *>(&m_Const) = 2)]; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'f_VLAConst' is not analysed by the malterlib checks because{{.*}}
	void f_VLAStmtExpr() { char b[({ m_Set = 4; 4; })]; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'f_VLAStmtExpr' is not analysed by the malterlib checks beca{{.*}}
	void f_VLAPtr() { char (*q)[(m_Set = 2)] = nullptr; (void)q; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'f_VLAPtr' is not analysed by the malterlib checks because i{{.*}}
	void f_VLAAddr() { char b[(*&m_Set += 1)]; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_VLAAddr' is not analysed by the malterlib checks because {{.*}}
	void f_VLAThis() { char b[(this->m_Set = 4)]; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'f_VLAThis' is not analysed by the malterlib checks because {{.*}}
	void f_VLAViaGlobal() { char b[(g_pActorS->m_Set = 4)]; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'f_VLAViaGlobal' is not analysed by the malterlib checks bec{{.*}}
	void f_VLARead(int n) { char b[n + 1]; (void)b; } // C: names no fixed member
};
void fg_VLAGlobal() { char b[(g_pActorS->m_Set = 1)]; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'fg_VLAGlobal' is not analysed by the malterlib checks becau{{.*}}
template <typename T> void fg_TplVLA(T &o) { char b[(o.m_Set = 1)]; (void)b; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'fg_TplVLA' is not analysed by the malterlib checks because {{.*}}
void fg_UseTplVLA(CActorS &a) { fg_TplVLA(a); }
