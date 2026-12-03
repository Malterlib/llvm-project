// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Fix list 3 of Assignment 35, F1 (reviews/audit-part-1; CONTRACTS.md §2.9, the block after the first audit of
// DMibReturnsPart): a nested call of a DMibReturnsPart function whose result is a CLASS BY VALUE (an iterator, a record)
// is judged by the nested-call argument rule like a pointer or reference result, in every spelling that initializes the
// returned object directly; the new engine accepted it whatever the callee was given. Both engines agree on every line.
#include "malterlib-actor-phase.h"
namespace NF1
{
	struct CIterator { int *m_pAt; };
	struct CRef { int *m_p; };
	struct CPart { int m_Value; int m_Array[2]; };
	CIterator fg_CopyIt(DMibReturnsPart() CIterator const &_It);
	CRef fg_RefOf(DMibReturnsPart() CPart *_p);
	CIterator g_It;
	CPart g_Part;
	struct CHolder
	{
		CIterator m_It;
		CIterator m_Other;
		DMibReturnsPart() CIterator f_It() const;
		DMibReturnsPart(m_It) CIterator f_MemberIt() const; // T:W a misuse of both engines: a slot whose iterator is returned by value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'f_MemberIt' is declared to return a part of its member 'm_It' (DMibReturnsPart), which is a pointer{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:35: warning: 'f_MemberIt' is declared to return a part of its member 'm_It' (DMibReturnsPart), which is a pointer{{.*}}
	};

	CIterator fg_W1(DMibReturnsPart() CIterator const &_It, CIterator const &_Other) { return fg_CopyIt(_Other); } // T:W another parameter
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:92: warning: 'fg_W1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:92: warning: 'fg_W1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_W2(DMibReturnsPart() CIterator const &_It) { return fg_CopyIt(g_It); } // T:W a global
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'fg_W2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:67: warning: 'fg_W2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_W3(DMibReturnsPart() CIterator const &_It) { return fg_CopyIt(CIterator{}); } // T:W a temporary
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:67: warning: 'fg_W3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:67: warning: 'fg_W3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_W4(DMibReturnsPart() CIterator const &_It, CIterator const &_Other) { return fg_CopyIt(fg_CopyIt(_Other)); } // T:W nested twice
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:92: warning: 'fg_W4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:92: warning: 'fg_W4' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_W5(DMibReturnsPart() CIterator const &_It, CIterator const &_Other, bool _b) { return _b ? fg_CopyIt(_It) : fg_CopyIt(_Other); } // T:W a conditional of two calls
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:101: warning: 'fg_W5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:101: warning: 'fg_W5' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_W6(DMibReturnsPart() CIterator const &_It, CIterator const &_Other) { return (fg_CopyIt(_It), fg_CopyIt(_Other)); } // T:W a comma
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:92: warning: 'fg_W6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:92: warning: 'fg_W6' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_W7(DMibReturnsPart() CIterator const &_It, CIterator const &_Other) { return {fg_CopyIt(_Other)}; } // T:W braces
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:92: warning: 'fg_W7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:92: warning: 'fg_W7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_W8(DMibReturnsPart() CIterator const &_It, CIterator const &_Other) { return CIterator(fg_CopyIt(_Other)); } // T:W a functional cast
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:92: warning: 'fg_W8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:92: warning: 'fg_W8' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_W9(DMibReturnsPart() CIterator const &_It, CIterator const &_Other) { CIterator const &r = fg_CopyIt(_Other); return r; } // T:W through a reference-to-const local
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:132: warning: 'fg_W9' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:132: warning: 'fg_W9' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CRef fg_W10(DMibReturnsPart() CPart *_p) { return fg_RefOf(&g_Part); } // T:W a record result given a global
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:52: warning: 'fg_W10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:52: warning: 'fg_W10' is declared to return a part of what it is given (DMibReturnsPart), but what it returns her{{.*}}
	CIterator fg_W11(DMibReturnsPart() CHolder const &_h, CHolder const &_Other) { return _Other.f_It(); } // T:W the object form on another object
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:88: warning: 'fg_W11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:88: warning: 'fg_W11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns her{{.*}}
	CIterator fg_W12(DMibReturnsPart() CHolder const &_h, CHolder const &_Other) { return _Other.f_MemberIt(); } // T:W the member form on another object
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:88: warning: 'fg_W12' is declared to return a part of what it is given (DMibReturnsPart), but what it returns her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:88: warning: 'fg_W12' is declared to return a part of what it is given (DMibReturnsPart), but what it returns her{{.*}}

	CIterator fg_C1(DMibReturnsPart() CIterator const &_It, CIterator const &_Other) { return fg_CopyIt(_It); } // T:C the root
	CIterator fg_C2(DMibReturnsPart() CIterator const &_It) { return fg_CopyIt(fg_CopyIt(_It)); } // T:C nested twice on the root
	CRef fg_C3(DMibReturnsPart() CPart *_p) { return fg_RefOf(_p); } // T:W both engines: through a pointer parameter a record result is no part (the VALUE reading is of the root's own slot)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: 'fg_C3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: 'fg_C3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here{{.*}}
	CIterator fg_C4(DMibReturnsPart() CHolder const &_h) { return _h.f_It(); } // T:C the object form on the root
}
