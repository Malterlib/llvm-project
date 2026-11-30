// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost line 361 p5:29: `fg_Op().m_pDescription = &Local` gives
// the member of what a call returns a local (a store into an object the
// solver can't name is a sink keyed by the member, CONTRACTS.md §2.5.0).
#include "malterlib-actor-phase.h"
namespace std { template <class T> class initializer_list { T const *b; unsigned long n; public: constexpr initializer_list(T const *_b, unsigned long _n) : b(_b), n(_n) {} constexpr initializer_list() : b(nullptr), n(0) {} }; }

struct CDescription { int m_Id = 0; };
inline constexpr CDescription gc_Description{1};
void fg_Need(DMibStaticStorage CDescription const *_p);

struct COperation
{
	DMibStaticStorage CDescription const *m_pDescription = nullptr;
	int m_Count = 0;
};
struct COuter { COperation m_Op; int m_X; };
void fg_U1() { CDescription Local; COuter O = {&Local, 1, 2}; (void)O; } // W brace elision
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
void fg_U2() { CDescription Local; COperation A[2] = {&gc_Description, 0, &Local, 1}; (void)A; } // W brace elision in array
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
struct CWithArray { COperation m_A[2]; };
void fg_U3() { CDescription Local; CWithArray W = {{{&gc_Description, 0}, {&Local, 1}}}; (void)W; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
void fg_U4() { CDescription Local; COuter O(COperation(&Local, 1), 2); (void)O; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
// lambda capturing struct by copy then assigning inside (mutable)
void fg_U5(COperation _Op) { CDescription Local; [_Op, &Local]() mutable { _Op.m_pDescription = &Local; fg_Need(_Op.m_pDescription); }(); } // W at the assignment
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
// assignment via compound literal (C-ism in C++ is a clang extension)
void fg_U6(COperation &_Op) { CDescription Local; _Op = (COperation){&Local, 1}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
// ternary of aggregates
void fg_U7(bool _b, COperation &_Op) { CDescription Local; _Op = _b ? COperation{&Local, 1} : COperation{}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
// statement expression
void fg_U8(COperation &_Op) { CDescription Local; _Op.m_pDescription = ({ &Local; }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
// annotated member assigned through a reference returned by a function
COperation &fg_Op();
void fg_U9() { CDescription Local; fg_Op().m_pDescription = &Local; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
// pointer to member applied
void fg_U10(COperation &_Op) { auto pm = &COperation::m_pDescription; CDescription Local; _Op.*pm = &Local; } // W at &
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a pointer to 'm_pDescription', a member declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// array new of aggregates
void fg_U11() { CDescription Local; auto *p = new COperation[2]{{&Local, 1}}; (void)p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
// init-list for std::initializer_list<COperation> argument
void fg_Take(std::initializer_list<COperation>);
void fg_U12() { CDescription Local; fg_Take({{&Local, 1}}); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to{{.*}}
