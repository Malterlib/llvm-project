// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=,ON %s malterlib-actor-phase,malterlib-thread-local-storage,malterlib-coroutine-thread-local-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// What a function declared DMibReturnsPartOrStatic() gives can be a part of what it was given (R410 (b)): it is taken for one wherever a part ends,
// changes or becomes invalid, as with DMibReturnsPart(): each line twice, by one word and by the other. W: reported; C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
template <typename T> T &&fg_Move(T &_v) noexcept { return static_cast<T &&>(_v); }
struct CPlain { int m_Value; }; struct CHolder { CPlain *m_p; CPlain *m_q; }; struct COuter { CHolder m_A; CHolder m_B; }; TCFuture<int> fg_Suspend(); extern thread_local CPlain t_X; inline CPlain *g_pOut; inline CPlain g_Plain;
template <typename F> struct TCHold { F m_f; }; struct CD { int m_V; }; struct CObj { int m_V; int f_Get(); };
template <typename T> void fg_Keep(DMibKeepsArgument T const &_v);
#define FORMS(N, WORD) CHolder &fg_Ref##N(WORD COuter &_o); CHolder *fg_Ptr##N(WORD CHolder *_p); CHolder fg_Copy##N(WORD CHolder _h); template <typename F> TCHold<F> fg_Hold##N(WORD F const &_f); \
	struct CFlag##N : NMib::NConcurrency::CActor { DMibActorPhaseFlag(Destroy) bool m_bGone = false; WORD void const *f_Get() const; WORD bool const &f_Flag() const; void f_W() { *(int *)f_Get() = 0; } void f_C() { const_cast<bool &>(f_Flag()) = false; } int f_R() { return *(int const *)f_Get(); } };
FORMS(E, DMibReturnsPartOrStatic()) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set
FORMS(P, DMibReturnsPart()) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'm_bGone' is the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it staying set
// a thread's data in it, after a suspension
TCFuture<int> a01() { COuter l{}; l.m_A.m_p = &t_X; CHolder c = fg_RefE(l); CPlain *p = c.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local da{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:129: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspension
TCFuture<int> a02() { COuter l{}; l.m_A.m_p = &t_X; CHolder c = fg_RefP(l); CPlain *p = c.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local da{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:129: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspension
TCFuture<int> a03() { CHolder l{}; l.m_q = &t_X; CHolder c = *fg_PtrE(&l); CPlain *p = c.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on another thread; refer to thread-local da{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:128: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspension
TCFuture<int> a04() { CHolder l{}; l.m_q = &t_X; CHolder c = *fg_PtrP(&l); CPlain *p = c.m_p; co_await fg_Suspend(); co_return p->m_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a pointer to thread-local data is stored in the member 'm_q', which can outlive the expression and be used on another thread; refer to thread-local da{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:128: warning: 'p' refers to thread-local data of the thread that ran before the suspension; the coroutine can resume on another thread; get it again after the suspension
TCFuture<int> a05() { COuter l{}; l.m_A.m_p = &g_Plain; CHolder c = fg_RefE(l); CPlain *p = c.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C
TCFuture<int> a06() { COuter l{}; l.m_A.m_p = &g_Plain; CHolder c = fg_RefP(l); CPlain *p = c.m_p; co_await fg_Suspend(); co_return p->m_Value; } // C
// a thread's data out of it, kept
void b01() { CHolder l{&t_X, nullptr}; CHolder d = fg_CopyE(l); g_pOut = d.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local da{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the expression and be used on another thread; refer to thread-loc{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void b02() { CHolder l{&t_X, nullptr}; CHolder d = fg_CopyP(l); g_pOut = d.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local da{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: a pointer to thread-local data is stored in the variable 'g_pOut', which can outlive the expression and be used on another thread; refer to thread-loc{{.*}}
// CHECK-MESSAGES-ON: :[[@LINE-3]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void b03() { CHolder l{&g_Plain, nullptr}; CHolder d = fg_CopyP(l); g_pOut = d.m_p; } // right; with KeptConstParameters it is said of the copy (known)
// CHECK-MESSAGES-ON: :[[@LINE-1]]:78: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
// a thread's data put into it: the thread's own with the one word, perhaps a static object's with the other
extern thread_local CHolder t_H; extern thread_local COuter t_O;
void c01() { fg_PtrE(&t_H)->m_p = &t_X; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local da{{.*}}
void c02() { fg_PtrP(&t_H)->m_p = &t_X; } // C
void c03() { CHolder &r = fg_RefE(t_O); r.m_p = &t_X; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: a pointer to thread-local data is stored in the member 'm_p', which can outlive the expression and be used on another thread; refer to thread-local da{{.*}}
void c04() { CHolder &r = fg_RefP(t_O); r.m_p = &t_X; } // C
void c05() { fg_PtrE(&t_H)->m_p = &g_Plain; } // C
