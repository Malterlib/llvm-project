// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 347, thread-local finding 2: an object made and given as the
// explicit object of a member function declared to give a part of it goes
// where the call's result goes, as the object form and a parameter so
// declared do (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
thread_local CPlain t_Plain;
struct CInner
{
	CInner(CPlain *_p) : m_p(_p) {}
	CPlain *m_p;
	DMibReturnsPart() CInner const &f_Self() const;
	CInner const &f_Explicit(this CInner const &_Self DMibReturnsPart());
};
CInner g_Inner(nullptr);
void fg_Explicit() { g_Inner = CInner(&t_Plain).f_Explicit(); } // W (not reported by e94503ca1f65)
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Object() { g_Inner = CInner(&t_Plain).f_Self(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Direct() { g_Inner = CInner(&t_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
void fg_Local() { CInner Local(&t_Plain); g_Inner = Local.f_Explicit(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a pointer to thread-local data is stored in the 'CInner' made of it, which can outlive the{{.*}}
