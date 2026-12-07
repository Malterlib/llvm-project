// RUN: %check_clang_tidy -check-suffix=NEW -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=OLD -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 46 item 1, the two reports the sixth rule's default switch would lose (lines marked // W must warn, // C
// must stay clean, under the new engine):
// (i) an xvalue of a member that never changes given to a bound actor call: the binder moves from it, a change as
//     `fg_Move` there is (CONTRACTS.md §2.2, Xvalue; r332). Given to a direct call, an xvalue bound to a reference to
//     const only reads (fix list 11, A-x1: the old engine reports it).
// (ii) a CONSTANT pointer to data member applied with `.*` / `->*` is that member's field access, for every rule.
#include "malterlib-actor-phase.h"
using NMib::fg_Move;
struct CValue { int m_Value = 0; void f_Clear(); };
CValue *g_pValue;
struct CApp : CActor
{
	void f_TakeRef(CValue const &_Value);
	void f_Take(CValue _Value);
	void f_TakeRR(CValue &&_Value);
	void f_TakeInt(int const &_Value);
	void f_Calls(TCActor<CApp> _Other)
	{
		_Other(&CApp::f_TakeRef, static_cast<CValue &&>(mp_Fixed)); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
		_Other(&CApp::f_Take, static_cast<CValue &&>(mp_Fixed)); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:25: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:25: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
		_Other(&CApp::f_TakeRR, static_cast<CValue &&>(mp_Fixed)); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:27: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:27: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
		_Other(&CApp::f_TakeRef, (CValue &&)mp_Fixed); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
		_Other(&CApp::f_TakeInt, static_cast<CValue &&>(mp_Fixed).m_Value); // W a part of it as an xvalue
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
		_Other(&CApp::f_TakeRef, fg_Move(mp_Fixed)); // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
		_Other(&CApp::f_TakeRef, static_cast<CValue const &&>(mp_Fixed)); // C a move from what is const is a copy
		_Other(&CApp::f_TakeRef, mp_Fixed); // C a copy
		_Other(&CApp::f_TakeRef, static_cast<CValue &&>(mp_Other)); // C not a member that never changes
	}
	CApp(TCActor<CApp> _Other)
	{
		_Other(&CApp::f_TakeRef, static_cast<CValue &&>(mp_Fixed)); // C a change while its object is made
		m_pE = &(this->*&CApp::mp_Fixed); // W a view that leaves
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:3: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
		(this->*&CApp::mp_Fixed).f_Clear(); // C a change while its object is made
	}
	void f_MemberPointers(CValue CApp::*_pm)
	{
		(this->*&CApp::mp_Fixed).f_Clear(); // W (the old engine reports the pointer's formation only)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:12: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:12: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
		constexpr auto pm = &CApp::mp_Fixed; // W the formation
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:24: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:24: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
		((*this).*pm).m_Value = 1; // W (the old engine reports the formation only)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:3: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
		(this->*_pm).m_Value = 1; // C which member it is can't be told
		g_pValue = &(this->*&CApp::mp_Other); // C
	}
	DMibSetInConstructor CValue mp_Fixed;
	CValue mp_Other;
	CValue *m_pE = nullptr;
};
// A constant pointer to the member made elsewhere, applied here: the root names the member through it (the scoping
// of the members that never change agrees with the lowering).
constexpr CValue CApp::*gc_pFixed = &CApp::mp_Fixed; // W the formation
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:38: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:38: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
void fg_ThroughGlobal(CApp &_App) { (_App.*gc_pFixed).m_Value = 1; } // W (the old engine reports the formation only)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:37: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
template <CValue CApp::*t_pMember> void fg_ThroughArgument(CApp &_App) { (_App.*t_pMember).f_Clear(); } // W (the old engine reports the formation only)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:74: warning: 'mp_Fixed' is declared to change only while its object is ma{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:81: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:81: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
template void fg_ThroughArgument<&CApp::mp_Fixed>(CApp &); // W the formation
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:35: warning: a pointer to 'mp_Fixed', a member declared DMibSetInConstruc{{.*}}
// DMibStaticStorage through a constant pointer to the member.
inline constexpr int gc_X = 1;
struct CS { DMibStaticStorage int const *m_p = &gc_X; int const *m_q = &gc_X; };
void fg_Store(CS &_s, int const *_pF)
{
	_s.*&CS::m_p = _pF; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:7: warning: a pointer to 'm_p', a member declared to point to what has s{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:17: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:7: warning: a pointer to 'm_p', a member declared to point to what has s{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:17: warning: 'm_p' is declared to point to what has static storage durati{{.*}}
	_s.*&CS::m_q = _pF; // C not annotated
	_s.*&CS::m_p = &gc_X; // C (the formation is reported, by both engines)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:7: warning: a pointer to 'm_p', a member declared to point to what has s{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:7: warning: a pointer to 'm_p', a member declared to point to what has s{{.*}}
}
