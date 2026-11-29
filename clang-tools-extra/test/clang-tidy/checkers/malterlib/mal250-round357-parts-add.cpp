// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 357, thread-local finding 1: in the thread-local walks an
// annotation's parts ADD where the result goes; they never replace what the
// call does with what it is given: the assignment operator writes its
// argument into the object, also one declared DMibReturnsPart, virtual or
// declaration-only, called with operator syntax or `.operator=(...)`, also
// into a coroutine's local. Each is reported as the unannotated twin is
// (lines marked // W must warn in one of the checks, // C must stay clean in
// both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
thread_local CPlain t_Plain;
struct CInner
{
	CInner(CPlain *_p) : m_p(_p) {}
	CInner(CInner const &) = default;
	CPlain *m_p;
	CInner const &operator=(DMibReturnsPart() CInner const &_Other);
};
struct CVirt
{
	CVirt(CPlain *_p) : m_p(_p) {}
	CVirt(CVirt const &) = default;
	CPlain *m_p;
	virtual CVirt const &operator=(DMibReturnsPart() CVirt const &_Other) { m_p = _Other.m_p; return _Other; }
};
struct CInnerPlain
{
	CInnerPlain(CPlain *_p) : m_p(_p) {}
	CInnerPlain(CInnerPlain const &) = default;
	CPlain *m_p;
	CInnerPlain const &operator=(CInnerPlain const &_Other);
};
CInner g_Inner(nullptr);
CVirt g_Virt(nullptr);
CInnerPlain g_InnerPlain(nullptr);
void fg_Assign() { g_Inner = CInner(&t_Plain); } // W (not reported by 37a5e3e01ef3): a declaration-only annotated operator =
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the expression and be u{{.*}}
void fg_AssignOut(CInner &o_Inner) { o_Inner = CInner(&t_Plain); } // W (not reported by 37a5e3e01ef3): into an out parameter
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:55: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the expression and be u{{.*}}
void fg_AssignNamed() { CInner Local(&t_Plain); g_Inner = Local; } // W (not reported by 37a5e3e01ef3): from a named local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:38: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the expression and be u{{.*}}
void fg_AssignCall() { g_Inner.operator=(CInner(&t_Plain)); } // W (not reported by 37a5e3e01ef3): `.operator=(...)`
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:49: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the expression and be u{{.*}}
void fg_AssignVirt(CVirt &o_Virt) { o_Virt = CVirt(&t_Plain); } // W (not reported by 37a5e3e01ef3): a virtual annotated operator =
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the 'CVirt' made of it, which can outlive the expression and be us{{.*}}
void fg_AssignVirtNamed(CVirt &o_Virt) { CVirt Local(&t_Plain); o_Virt = Local; } // W (not reported by 37a5e3e01ef3): the same from a named local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:54: warning: a pointer to thread-local data is stored in the 'CVirt' made of it, which can outlive the expression and be us{{.*}}
void fg_AssignVirtGlobal() { g_Virt = CVirt(&t_Plain); } // W: control: on a global, its body used
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:45: warning: a pointer to thread-local data is stored in the 'CVirt' made of it, which can outlive the expression and be us{{.*}}
void fg_AssignPlain() { g_InnerPlain = CInnerPlain(&t_Plain); } // W: control: the unannotated twin
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:52: warning: a pointer to thread-local data is stored in the 'CInnerPlain' made of it, which can outlive the expression and{{.*}}
TCFuture<int> fg_Coroutine() { CInner Local(nullptr); Local = CInner(&t_Plain); co_await fg_Suspend(); co_return Local.m_p->m_Value; } // W (not reported by 37a5e3e01ef3): into a coroutine's local
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:70: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the expression and be u{{.*}}
