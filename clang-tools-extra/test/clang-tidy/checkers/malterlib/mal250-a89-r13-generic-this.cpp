// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// From the thirteenth review's e04-generic-this.cpp (Assignment 89 group 1x).
// e04: T14, "A capture of any other type (CApp *, CApp &) and the closure's this are judged in its body, in every
// instantiation" against the code (closureEntryDependent: the `this` capture in a class template's member is
// generic, the implementer's decision 7). A class template whose object holds a pointer to the holder (T8).
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CEntry { int m_Value = 0; };
struct CHolder { DMibActorEntries(Destroy) TCMap<int, CEntry> m_Items; };
inline TCFunction<void ()> g_fKept;
template <typename T>
struct TCBox
{
	T *m_pH = nullptr;
	CHolder *m_pPlain = nullptr;
	void f_1() { m_pH->m_Items.f_Clear(); } // W generic object (judged at the call) [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_2() { auto f = [this] { m_pH->m_Items.f_Clear(); }; g_fKept = f; } // C the closure's this: judged in its body (T14) [switch: W, R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
// FIXME(E2): silent here until the closure's `this` of a class template's member is its own object, which lands with F11 (alone it adds framework reports).
	void f_3() { m_pPlain->m_Items.f_Clear(); } // W? a non-dependent member of the generic object
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_4() { auto f = [this] { m_pPlain->m_Items.f_Clear(); }; g_fKept = f; } // W the closure's this, a non-dependent member
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_5() { auto f = [pH = m_pH] { pH->m_Items.f_Clear(); }; g_fKept = f; } // W? an init-capture of the dependent member (declared auto)
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	void f_6() { auto f = [this] { m_pH->m_Items.f_Clear(); }; f(); } // ? called in place [switch: W, R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_Items' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
struct CApp : CPhaseActor
{
	CHolder mp_Holder;
	TCBox<CHolder> mp_Box;
	void f_Use() { mp_Box.m_pH = &mp_Holder; mp_Box.m_pPlain = &mp_Holder; mp_Box.f_1(); mp_Box.f_2(); mp_Box.f_3(); mp_Box.f_4(); mp_Box.f_5(); mp_Box.f_6(); } // C [switch R2: reported where the rule puts it]
};
