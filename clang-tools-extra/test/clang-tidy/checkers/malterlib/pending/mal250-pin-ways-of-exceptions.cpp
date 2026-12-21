// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/../Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/../Inputs

// The ways an exception takes, and those on which a suspended coroutine is destroyed, count for "on every way": for ownership
// that leaves and for a pointer given another value before a local ends (R56, B8).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
namespace NOwned
{
	template <typename t_CType> struct TCUniquePointer
	{
		TCUniquePointer(); TCUniquePointer(TCUniquePointer &&_Other) noexcept; TCUniquePointer &operator = (TCUniquePointer &&_Other) noexcept; ~TCUniquePointer();
		DMibReturnsPart() t_CType *f_Get() const noexcept; DMibReleasesOwned DMibReturnsPart() t_CType *f_Detach() noexcept;
	};
}
using CUnique = NOwned::TCUniquePointer<CD>;
CUnique fg_MakeUnique();
inline CD *g_p = nullptr;
inline CUnique g_Unique;
void fg_May();
void fg_MayNot() noexcept;
void fg_Use(CD const *_p) noexcept;
TCFuture<int> fg_Work();
void f_4() { CD const *p = nullptr; { CD L; p = &L; fg_Use(p); p = nullptr; } fg_May(); fg_Use(p); } // C [7.5.2]
void f_21() { auto p = fg_MakeUnique(); g_p = p.f_Get(); fg_May(); p.f_Detach(); } // W [7.6.2] on the way of an exception *p ends
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'p'{{.*}}
void f_22() { auto p = fg_MakeUnique(); g_p = p.f_Get(); int *q = new int; delete q; p.f_Detach(); } // W [2.1.3] an allocation can throw
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'p'{{.*}}
TCFuture<int> f_23() { auto p = fg_MakeUnique(); g_p = p.f_Get(); co_await fg_Work(); p.f_Detach(); co_return 1; } // W [7.6.2] the coroutine can be destroyed there
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: {{.*}}'p'{{.*}}
