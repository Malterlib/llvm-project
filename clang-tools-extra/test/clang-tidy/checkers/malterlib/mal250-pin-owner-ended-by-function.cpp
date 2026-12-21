// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A view of what an owner owned, that the function releases or ends itself, is judged by what then holds the ownership; an owner
// that is ended on the way ends it.
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; };
namespace NOwned
{
	template <typename t_CType> struct TCUniquePointer
	{
		TCUniquePointer(); explicit TCUniquePointer(t_CType *_p); TCUniquePointer(TCUniquePointer &&_Other); TCUniquePointer &operator = (TCUniquePointer &&_Other); TCUniquePointer &operator = (decltype(nullptr)); ~TCUniquePointer();
		DMibReturnsPart() t_CType *operator -> () const; DMibReturnsPart() t_CType &operator * () const; DMibReturnsPart() t_CType *f_Get() const;
		DMibReleasesOwned DMibReturnsPart() t_CType *f_Detach(); DMibReplacesHeldValue void f_Clear();
	};
}
using CUnique = NOwned::TCUniquePointer<CD>;
CUnique fg_MakeUnique();
inline CD *g_p = nullptr;
inline CUnique g_Unique;
void f_1() { auto p = fg_MakeUnique(); g_p = p.f_Get(); p.f_Clear(); } // W [7.6.5] ended here
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument{{.*}}
void f_2() { auto p = fg_MakeUnique(); g_p = p.f_Get(); p = fg_MakeUnique(); } // W [7.6.5] given another object
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument{{.*}}
void f_3() { auto p = fg_MakeUnique(); g_p = p.f_Get(); p = nullptr; } // W [7.6.5]
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument{{.*}}
void f_5() { auto p = fg_MakeUnique(); CUnique q(p.f_Detach()); g_p = q.f_Get(); } // W [7.6.5]
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'q' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument{{.*}}
void f_11() { auto p = fg_MakeUnique(); g_p = p.f_Get(); p.f_Detach(); } // C [7.6.2] released, never ended
void f_12() { auto p = fg_MakeUnique(); CUnique q(p.f_Detach()); g_p = q.f_Get(); g_Unique = fg_Move(q); } // C [7.6.5] what then holds it is a global
void f_13() { auto p = fg_MakeUnique(); g_p = p.f_Detach(); p = fg_MakeUnique(); } // C [7.6.5] the former was released before
void f_14() { auto p = fg_MakeUnique(); CD *q = p.f_Get(); q->m_V = 1; p.f_Clear(); } // C [7.6.5] the view is not kept
