// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// D19: the const of a collection cast away through a view no name reaches is reported outside a template's instantiation,
// and in the instantiation of a template's member where the template's PATTERN already names the collection's class by its
// class template (an actor class template's `TCMap<t_CKey, int> const &fp_C() const`). GENERIC code, where the pattern's
// type is a bare template parameter or a dependent name, is exempt: its caller is judged. W: reported, C: clean.
#include "malterlib-actor-phase.h"
template <typename t_CKey>
struct TCApp : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<t_CKey, int> mp_M;
	NMib::NContainer::TCMap<t_CKey, int> const &fp_C() const { return mp_M; }
	void f_Cast() { const_cast<NMib::NContainer::TCMap<t_CKey, int> &>(fp_C()).f_Clear(); } // W: the pattern names the class by its template
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_Local() { auto &rC = const_cast<NMib::NContainer::TCMap<t_CKey, int> &>(fp_C()); rC.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
};
template <typename t_CType>
void fg_Generic(t_CType const &_Value) { const_cast<t_CType &>(_Value).f_Clear(); } // C: generic code: a bare template parameter
struct CPlain : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) NMib::NContainer::TCMap<int, int> mp_M;
	NMib::NContainer::TCMap<int, int> const &fp_C() const { return mp_M; }
	void f_Cast() { const_cast<NMib::NContainer::TCMap<int, int> &>(fp_C()).f_Clear(); } // W: outside a template
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f)
	void f_Generic() { fg_Generic(mp_M); } // C
};
void fg_Use(TCApp<int> &_App)
{
	_App.f_Cast();
	_App.f_Local();
}
