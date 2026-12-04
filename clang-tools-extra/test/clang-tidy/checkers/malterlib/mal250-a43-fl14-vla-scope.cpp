// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibSetInConstructor', malterlib-actor-phase.DebugExclusions: list}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | FileCheck %s --check-prefix=ACC --implicit-check-not=exclusion-unaccounted

// Fix list 14 item 1 (reviews/audit-sixth-2 A-F1): the sixth rule runs the engine only in functions whose code can
// change a fixed member; the code written in a TYPE counts (an array of variable length's size, in a declaration, a
// typedef, an alias, a pointer to one). Such a function is not analysed (a variably modified type): it is warned,
// never silently out of scope.

// The scoping's gate (fix list 14 item 3): a second, plain walk of everything in each root (implicit code, types,
// the defaults it uses); a root it finds naming a fixed member outside the scope is unaccounted.
// ACC: exclusion-accounting definitions {{[0-9]+}} unaccounted 0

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

// Fix list 14 item 2: the operand of `sizeof` whose type is an array of variable length is evaluated (and so is the
// size in its type): one predicate for the flow lowering, its walks and malterlib-cast-away-const's table.
inline int g_ISize;
struct CActorZ : CActor
{
	DMibSetInConstructor int m_Set = 0;
	void f_VLACast(void *p) { g_ISize = sizeof(*(char (*)[(m_Set = 1)])p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'f_VLACast' is not analysed by the malterlib checks because {{.*}}
	void f_SizeofPlain() { g_ISize = sizeof(m_Set = 1); } // C: unevaluated
	void f_SizeofPointer(void *p) { g_ISize = sizeof((char (*)[4])p); } // C
};
