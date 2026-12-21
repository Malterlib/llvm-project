// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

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
void f_1() { auto p = fg_MakeUnique(); g_p = p.f_Get(); fg_MayNot(); p.f_Detach(); } // C [7.6.2] nothing throws between
void f_2() { auto p = fg_MakeUnique(); g_p = p.f_Get(); g_Unique = fg_Move(p); fg_May(); } // C [7.6.2] left before
TCFuture<int> f_3() { auto p = fg_MakeUnique(); co_await fg_Work(); g_p = p.f_Get(); p.f_Detach(); co_return 1; } // C [7.6.2] suspended before the view is kept
void f_24() { CD const *p = nullptr; try { CD L; p = &L; fg_May(); p = nullptr; } catch (...) { fg_Use(p); } } // W [7.5.2]
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' e{{.*}}
