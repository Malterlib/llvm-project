// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibOwnsLinked on an intrusive collection held by value (one that links objects and doesn't own them): what is
// linked in it belongs to the object. The result of a DMibReturnsReachable() accessor (the object form) called on such
// a member that is a part is a part of the object; a value given to the linking parameter (EntryUnlinkingMethods) of a
// function called on it is a part from that call on, and a value stored into a member declared DMibOwnedPart is a part
// from the store on: of the returns those run before on every way, after every store into the local that holds it.
// Without the declaration the accessor's result is only reachable. W: reported in both runs; C: clean.
#include "malterlib-actor-phase.h"
namespace NOwnsLinked
{
	template <typename t_CData>
	struct TCIntrusiveList
	{
		DMibReturnsReachable() t_CData *f_GetFirst() const;
		void f_Insert(t_CData *_pData);
		t_CData *m_pFirst = nullptr;
	};
	// The framework's own intrusive list declares its linking parameter.
	template <typename t_CData>
	struct TCDeclaredList
	{
		void f_Link(DMibUnlinksEntry t_CData *_pData);
	};
}
struct CMember { int m_Object = 0; CMember *m_pNext = nullptr; };
CMember *fg_Create();
struct CData { DMibOwnsLinked NOwnsLinked::TCIntrusiveList<CMember> m_List; };
struct CDataNot { NOwnsLinked::TCIntrusiveList<CMember> m_List; };
struct CDeclared { DMibOwnsLinked NOwnsLinked::TCDeclaredList<CMember> m_List; };
struct COwning
{
	CData mp_Data;
	CDataNot mp_DataNot;
	CDeclared mp_Declared;
	DMibReturnsPart() CMember *f_First() const { return mp_Data.m_List.f_GetFirst(); } // C what the member owns
	DMibReturnsPart() CMember *f_FirstNot() const { return mp_DataNot.m_List.f_GetFirst(); } // W only reachable
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:57: warning: 'f_FirstNot' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:57: warning: 'f_FirstNot' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsReachable() CMember *f_FirstReach() const { return mp_DataNot.m_List.f_GetFirst(); } // C reachable
	DMibReturnsPart() int &f_Insert() { CMember *pData = fg_Create(); mp_Data.m_List.f_Insert(pData); return pData->m_Object; } // C linked before the return
	DMibReturnsPart() int &f_InsertNot() { CMember *pData = fg_Create(); mp_DataNot.m_List.f_Insert(pData); return pData->m_Object; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:113: warning: 'f_InsertNot' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:113: warning: 'f_InsertNot' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() int &f_InsertEarly(bool _b) { CMember *pData = fg_Create(); if (_b) return pData->m_Object; mp_Data.m_List.f_Insert(pData); return pData->m_Object; } // W the first return only
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:95: warning: 'f_InsertEarly' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:95: warning: 'f_InsertEarly' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() int &f_LinkDeclared() { CMember *pData = fg_Create(); mp_Declared.m_List.f_Link(pData); return pData->m_Object; } // C linked by a parameter declared DMibUnlinksEntry
	DMibReturnsPart() int &f_InsertReassigned() { CMember *pData = fg_Create(); mp_Data.m_List.f_Insert(pData); pData = fg_Create(); return pData->m_Object; } // W another value after the link
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:138: warning: 'f_InsertReassigned' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:138: warning: 'f_InsertReassigned' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
};
struct CVector
{
	DMibOwnedPart int *mp_pData = nullptr;
	int *mp_pRaw = nullptr;
	int m_Len = 0;
	DMibReturnsPart() int *f_Grow(int _n) { int *pArray = new int[m_Len + _n]; mp_pData = pArray; return pArray + m_Len; } // C stored into the owned member before the return
	DMibReturnsPart() int *f_GrowRaw(int _n) { int *pArray = new int[m_Len + _n]; mp_pRaw = pArray; return pArray + m_Len; } // W a raw pointer member
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:105: warning: 'f_GrowRaw' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:105: warning: 'f_GrowRaw' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() int *f_GrowEarly(int _n) { int *pArray = new int[m_Len + _n]; if (_n) return pArray; mp_pData = pArray; return pArray; } // W the first return only
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:97: warning: 'f_GrowEarly' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:97: warning: 'f_GrowEarly' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
};
// Misuses: only on a member of a class type held by value.
struct CMisused
{
	DMibOwnsLinked int *m_p = nullptr; // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:22: warning: 'm_p' is declared DMibOwnsLinked, but it is 'int *', not a collection held by value, which is a misuse: the annotation says what is linked in the member it is written on belongs to the object; it credits nothing [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:22: warning: 'm_p' is declared DMibOwnsLinked, but it is 'int *', not a collection held by value{{.*}}
	DMibOwnsLinked NOwnsLinked::TCIntrusiveList<CMember> &m_rList; // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:56: warning: 'm_rList' is declared DMibOwnsLinked, but it is{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:56: warning: 'm_rList' is declared DMibOwnsLinked, but it is{{.*}}
};
void fg_Misused(DMibOwnsLinked NOwnsLinked::TCIntrusiveList<CMember> &_List); // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:71: warning: '_List' is declared with an annotation ('malterlib-owns-linked') on a declaration kind it isn't for{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:71: warning: '_List' is declared with an annotation ('malterlib-owns-linked') on a declaration kind it isn't for{{.*}}
