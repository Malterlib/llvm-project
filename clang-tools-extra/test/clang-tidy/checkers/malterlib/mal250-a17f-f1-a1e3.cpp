// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17f, item 2 (F1, the fourth engine audit's var/a1e3.cpp): a closure that isn't called in place leaves with
// everything it captures by reference, where it is made; only a lambda called in place is followed (CONTRACTS.md §2.5.0
// after the fourth audit). Every report of the new engine pinned; lines marked B are bugs.
#include "malterlib-actor-phase.h"
// Attack 1(e): a non-template callee taking a non-owning function reference and keeping it.
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
struct CFnRef
{
	template <typename F> CFnRef(F &_f) : m_pObj(&_f), m_pCall([](void *_p) { (*static_cast<F *>(_p))(); }) {}
	void operator ()() const { m_pCall(m_pObj); }
	void *m_pObj;
	void (*m_pCall)(void *);
};
CFnRef *g_pRef;
void fg_StoreRef(CFnRef const &_r) { g_pRef = new CFnRef(_r); }
void fg_StoreRefDecl(CFnRef _r);
void fg_RunRef(CFnRef _r) { _r(); }
void x1(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; fg_StoreRef(l); } // B kept through a non-owning reference type
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void x2(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; fg_StoreRefDecl(l); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:91: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void x3(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; fg_RunRef(l); } // C runs during the call
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:85: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
void x4(DMibStaticStorage int const *_p) { auto l = [&] { fg_Need(_p); }; CFnRef r(l); g_pRef = new CFnRef(r); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:84: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
