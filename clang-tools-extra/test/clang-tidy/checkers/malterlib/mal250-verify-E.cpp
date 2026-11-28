// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// VERIFY-GRAMMAR E, DMibReturnsPart: the verification of each return of a
// function declared so (accepted, marked C, and reported, marked W), its
// declaration rules, and the credit of B by declarations only.
#include "malterlib-actor-phase.h"

struct CInner { int m_Value = 0; };
struct CPart
{
	int m_Value = 0;
	int m_Array[2] = {};
	CInner m_Inner;
	mutable int m_Cache = 0;
	int &m_rOther;
	int *m_pOther = nullptr;
};
inline int g_Shared = 0;
inline CPart g_StaticPart{0, {}, {}, 0, g_Shared};

// Each line of the list of what may be returned.
int *fg_Null(DMibReturnsPart() CPart *_pPart) { return nullptr; } // C null
CPart *fg_Itself(DMibReturnsPart() CPart *_pPart) { return _pPart; } // C the parameter
CPart &fg_Reference(DMibReturnsPart() CPart &_Part) { return _Part; } // C
int *fg_Member(DMibReturnsPart() CPart *_pPart) { return &_pPart->m_Value; } // C a by-value member
int const &fg_Nested(DMibReturnsPart() CPart const &_Part) { return _Part.m_Inner.m_Value; } // C
int *fg_Element(DMibReturnsPart() CPart &_Part, int _i) { return &_Part.m_Array[_i]; } // C an element of a built-in array
int *fg_Stepped(DMibReturnsPart() CPart &_Part) { return _Part.m_Array + 1; } // C a pointer stepped by a number
int &fg_Entry(DMibReturnsPart() NMib::NContainer::TCVector<int> &_Values) { return _Values[0]; } // C an entry of a declared owner by its accessor
int *fg_Through(DMibReturnsPart() CPart &_Part) { return fg_Member(&_Part); } // C what a callee declared so gives given a part
int *fg_Tracked(DMibReturnsPart() CPart &_Part, bool _b)
{
	int *p = &_Part.m_Value;
	if (_b)
		p = &_Part.m_Array[0];
	return p; // C a tracked local whose reaching values are parts
}
int *fg_Conditional(DMibReturnsPart() CPart &_Part, bool _b) { return _b ? &_Part.m_Value : nullptr; } // C
int const *fg_Loop(DMibReturnsPart() CPart const &_Part)
{
	for (int const &Each : _Part.m_Array)
		if (Each)
			return &Each; // C the loop variable of a range-for over a part
	return nullptr;
}
struct CObject
{
	DMibReturnsPart() int *f_Value() { return &m_Value; } // C a part of the object it is called on
	DMibReturnsPart() CObject &f_Self() { return *this; } // C
	int m_Value = 0;
};
template <typename T> T *fg_Generic(DMibReturnsPart() T *_p) { return _p; } // C (verified in its instantiation)

// Otherwise: reported at the return.
int *fg_Global(DMibReturnsPart() CPart *_pPart) { return &g_Shared; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'fg_Global' is declared to return a part of what it is given (D{{.*}}
int *fg_Mutable(DMibReturnsPart() CPart const *_pPart) { return &_pPart->m_Cache; } // W a mutable member isn't part of it
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'fg_Mutable' is declared to return a part of what it is given ({{.*}}
int *fg_ThroughReference(DMibReturnsPart() CPart *_pPart) { return &_pPart->m_rOther; } // W what a reference member refers to
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'fg_ThroughReference' is declared to return a part of what it i{{.*}}
int *fg_ThroughPointer(DMibReturnsPart() CPart *_pPart) { return _pPart->m_pOther; } // W what a pointer member points to
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'fg_ThroughPointer' is declared to return a part of what it is {{.*}}
int *fg_Other(DMibReturnsPart() CPart *_pPart, CPart *_pOther) { return &_pOther->m_Value; } // W the other argument
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'fg_Other' is declared to return a part of what it is given (DM{{.*}}
int *fg_Undeclared(CPart *_pPart) { return &_pPart->m_Value; }
int *fg_ThroughUndeclared(DMibReturnsPart() CPart *_pPart) { return fg_Undeclared(_pPart); } // W a callee not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'fg_ThroughUndeclared' is declared to return a part of what it {{.*}}
int *fg_Repointed(DMibReturnsPart() int *_pValue, int *_pOther)
{
	_pValue = _pOther;
	return _pValue; // W the parameter pointed elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Repointed' is declared to return a part of what it is given{{.*}}
}
int *fg_ConstRemoved(DMibReturnsPart() CPart const &_Part) { return const_cast<int *>(&_Part.m_Value); } // W a cast that removes const
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'fg_ConstRemoved' is declared to return a part of what it is g{{.*}}
struct CObjectOther
{
	DMibReturnsPart() int *f_Value() { return &g_Shared; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'f_Value' is declared to return a part of what it is given (DMib{{.*}}
};
inline int *g_pInstantiate = fg_Generic(&g_Shared);

// The declaration rules.
int *fg_ByValue(DMibReturnsPart() int _Value); // W a parameter that what is returned can't be part of
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_Value' is declared to be what 'fg_ByValue' returns a part of (D{{.*}}
int fg_Number(DMibReturnsPart() CPart &_Part); // W a result that can't refer to anything
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_Part' is declared to be what 'fg_Number' returns a part of (DMib{{.*}}
DMibReturnsPart() int *fg_NoObject(); // W not a member function
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'fg_NoObject' is declared to return a part of the object it is {{.*}}
struct CDeclarations
{
	DMibReturnsPart() static int *fs_Static(); // W a static member function
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'fs_Static' is declared to return a part of the object it is c{{.*}}
	DMibReturnsPart() int f_Number(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'f_Number' is declared to return a part of what it is given (DM{{.*}}
	DMibReturnsPart() virtual int *f_Virtual(); // C
	virtual int *f_Given(DMibReturnsPart() CPart &_Part); // C
};
struct CDeclarationsDerived : CDeclarations
{
	int *f_Virtual() override; // W an override declared otherwise
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'f_Virtual' isn't declared to return a part of what it is given {{.*}}
	int *f_Given(CPart &_Part) override; // W
// CHECK-MESSAGES: :[[@LINE-1]]:7: warning: 'f_Given' isn't declared to return a part of what it is given (D{{.*}}
};

// B by declarations only: what a callee declared DMibReturnsPart gives is
// never static storage (a part can be an entry of an owner in it); one
// declared DMibStaticStorage on its result is.
void fg_NeedStatic(DMibStaticStorage int const *_p);
DMibStaticStorage int const *fg_StaticMember();
void fg_CreditStatic(CPart &_Local)
{
	fg_NeedStatic(fg_Member(&g_StaticPart)); // W a part, even of static data
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: '_p' is declared to point to what has static storage duration{{.*}}
	fg_NeedStatic(fg_StaticMember()); // C declared DMibStaticStorage on its result
	fg_NeedStatic(fg_Member(&_Local)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: '_p' is declared to point to what has static storage duration{{.*}}
	fg_NeedStatic(fg_Undeclared(&g_StaticPart)); // W not declared so, whatever its body
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: '_p' is declared to point to what has static storage duration{{.*}}
}

// DMibReturnsPart(Member): each return rooted at `this->Member`.
struct CNamed
{
	DMibReturnsPart(m_Part) int *f_Value() { return &m_Part.m_Value; } // C a part of the member named
	DMibReturnsPart(m_Part) CPart &f_Whole() { return (*this).m_Part; } // C the member itself
	DMibReturnsPart(m_Values) int &f_Entry() { return m_Values[0]; } // C an entry of it by an accessor of a declared owner
	DMibReturnsPart(m_Part) int *f_Other() { return &m_Other; } // W another member of the object
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'f_Other' is declared to return a part of what it is given (DMib{{.*}}
	DMibReturnsPart(m_Part) CNamed *f_Self() { return this; } // W the object as a whole isn't part of the member
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'f_Self' is declared to return a part of what it is given (DMibR{{.*}}
	DMibReturnsPart(m_Missing) int *f_Missing(); // W a name no member of the class has
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'f_Missing' is declared to return a part of its member 'm_Missi{{.*}}
	DMibReturnsPart(m_Part) virtual int *f_Virtual(); // C
	CPart m_Part{0, {}, {}, 0, g_Shared};
	NMib::NContainer::TCVector<int> m_Values;
	int m_Other = 0;
};
struct CNamedDerived : CNamed
{
	DMibReturnsPart(m_Values) int *f_Virtual() override; // W an override naming another member
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'f_Virtual' isn't declared to return a part of what it is give{{.*}}
};
int *fg_NamedOnParameter(DMibReturnsPart(m_Value) CPart *_pPart); // W a member is named only on a member function
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_pPart' is declared to be what 'fg_NamedOnParameter' returns a{{.*}}
