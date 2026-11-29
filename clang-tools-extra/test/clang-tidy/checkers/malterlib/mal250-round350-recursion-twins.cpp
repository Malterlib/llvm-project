// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.annotated
// RUN: clang-tidy --checks='-*,malterlib-coroutine-thread-local-reference' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.coroutine-thread-local-reference.plain
// RUN: diff %t.coroutine-thread-local-reference.annotated %t.coroutine-thread-local-reference.plain
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.annotated
// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -I %S/Inputs -DMAL_UNANNOTATED 2>&1 | sed -n -E 's/^.*[.]cpp:([0-9]+:[0-9]+): warning: (.*)$/\1 \2/p' | sort > %t.thread-local-storage.plain
// RUN: diff %t.thread-local-storage.annotated %t.thread-local-storage.plain
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=COROUTINE -std=c++23-or-later %s malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 350, thread-local finding 4 (a required property): a body whose
// summary is still being worked out (recursion, mutual recursion) is a
// visible body, never "unseen": the annotated and the unannotated run
// (-DMAL_UNANNOTATED, DMibReturnsPart made nothing) give identical reports,
// and the two definition orders of a mutual recursion (NGFirst, NFFirst)
// give the same result (lines marked // W must report the store into g_p or
// the use after the suspension, // C must not; other stores are pinned).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Suspend();
struct CPlain { int m_Value; };
thread_local CPlain t_X;
CPlain g_Other;
CPlain *g_p;
struct CRef { CPlain *m_p; CPlain *m_q; };
inline CRef &fg_Rec(DMibReturnsPart() CRef &_r, int n) { return n ? fg_Rec(_r, n - 1) : _r; }
inline CPlain *fg_RecP(DMibReturnsPart() CPlain *_p, int n) { return n ? fg_RecP(_p, n - 1) : _p; }
inline CPlain *&fg_RecS(DMibReturnsPart() CRef &_r, int n) { return n ? fg_RecS(_r, n - 1) : _r.m_p; }
void fg_A(int n) { CRef Local{&t_X, nullptr}; g_p = fg_Rec(Local, n).m_p; } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:31: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
void fg_B(int n) { CRef Local{&t_X, nullptr}; g_p = fg_Rec(Local, n).m_q; } // C: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:31: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
void fg_C(int n) { g_p = fg_RecP(&t_X, n); } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:26: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
void fg_D(int n) { CRef Local{&t_X, nullptr}; g_p = fg_RecS(Local, n); } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:31: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:53: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
void fg_E(int n) { CRef Local{nullptr, nullptr}; fg_RecS(Local, n) = &t_X; g_p = Local.m_q; } // C (reported by bfd9062ece88): the body followed alone, as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:70: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
void fg_F(int n) { CRef Local{&t_X, nullptr}; fg_RecS(Local, n) = &g_Other; g_p = Local.m_p; } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:31: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:83: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
TCFuture<int> fg_G(int n) { CRef Local{&t_X, nullptr}; CPlain *p = fg_Rec(Local, n).m_q; co_await fg_Suspend(); co_return p->m_Value; } // C: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
TCFuture<int> fg_H(int n) { CRef Local{&t_X, nullptr}; CPlain *p = fg_Rec(Local, n).m_p; co_await fg_Suspend(); co_return p->m_Value; } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:40: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on {{.*}}
// CHECK-MESSAGES-COROUTINE: :[[@LINE-2]]:123: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
TCFuture<int> fg_J(int n) { CPlain *p = fg_RecP(&t_X, n); co_await fg_Suspend(); co_return p->m_Value; } // W: as unannotated
// CHECK-MESSAGES-COROUTINE: :[[@LINE-1]]:92: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on anot{{.*}}
namespace NGFirst
{
	CPlain *&fg_F1(CRef &_r, int n);
	inline CPlain *&fg_G1(DMibReturnsPart() CRef &_r, int n) { return n ? fg_F1(_r, n - 1) : _r.m_p; }
	inline CPlain *&fg_F1(CRef &_r, int n) { return n ? fg_G1(_r, n - 1) : _r.m_p; }
	void fg_UseF(int n) { CRef Local{nullptr, nullptr}; fg_F1(Local, n) = &t_X; g_p = Local.m_q; } // C: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:72: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
	void fg_UseG(int n) { CRef Local{nullptr, nullptr}; fg_G1(Local, n) = &t_X; g_p = Local.m_q; } // C: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:72: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
	void fg_UseFm(int n) { CRef Local{nullptr, nullptr}; fg_F1(Local, n) = &t_X; g_p = Local.m_p; } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
	void fg_UseGm(int n) { CRef Local{nullptr, nullptr}; fg_G1(Local, n) = &t_X; g_p = Local.m_p; } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
}
namespace NFFirst
{
	CPlain *&fg_G1(DMibReturnsPart() CRef &_r, int n);
	inline CPlain *&fg_F1(CRef &_r, int n) { return n ? fg_G1(_r, n - 1) : _r.m_p; }
	inline CPlain *&fg_G1(CRef &_r, int n) { return n ? fg_F1(_r, n - 1) : _r.m_p; }
	void fg_UseF(int n) { CRef Local{nullptr, nullptr}; fg_F1(Local, n) = &t_X; g_p = Local.m_q; } // C (reported by bfd9062ece88): as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:72: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
	void fg_UseG(int n) { CRef Local{nullptr, nullptr}; fg_G1(Local, n) = &t_X; g_p = Local.m_q; } // C (reported by bfd9062ece88): as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:72: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
	void fg_UseFm(int n) { CRef Local{nullptr, nullptr}; fg_F1(Local, n) = &t_X; g_p = Local.m_p; } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
	void fg_UseGm(int n) { CRef Local{nullptr, nullptr}; fg_G1(Local, n) = &t_X; g_p = Local.m_p; } // W: as unannotated
// CHECK-MESSAGES-STORAGE: :[[@LINE-1]]:73: warning: a pointer to thread-local data is stored in what the expression refers to, which can outlive the expression an{{.*}}
// CHECK-MESSAGES-STORAGE: :[[@LINE-2]]:85: warning: a pointer to thread-local data is stored in the variable 'g_p', which can outlive the expression and be used o{{.*}}
}
