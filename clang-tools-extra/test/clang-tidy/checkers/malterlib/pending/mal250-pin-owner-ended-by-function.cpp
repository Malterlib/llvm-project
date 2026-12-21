// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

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
void f_4() { auto p = fg_MakeUnique(); g_p = p.f_Get(); CUnique q(p.f_Detach()); } // W [7.6.5] the owner that took it ends here
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
void f_6() { auto p = fg_MakeUnique(); g_p = p.f_Get(); { CUnique q(fg_Move(p)); } } // W [7.6.5] ended on the way
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}
