// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// VERIFY-GRAMMAR B, DMibStaticStorage: one case for each line of proven(V)
// and of where it is asked (accepted, marked C), and one for each
// "otherwise" family (reported, marked W).
#include "malterlib-actor-phase.h"

struct CDescription { int m_Id = 0; int m_Array[2] = {}; };
inline constexpr CDescription gc_Description{1};
inline CDescription g_Description;
thread_local CDescription tl_Description;
inline CDescription g_Array[4];
extern CDescription &g_rDescription;
DMibStaticStorage inline CDescription const *g_pStatic = &gc_Description; // C a variable's initializer
DMibStaticStorage inline CDescription const *g_pForeign = &tl_Description; // W thread_local
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'g_pForeign' is declared to point to what has static storage{{.*}}
DMibStaticStorage CDescription const *fg_Static();
CDescription const *fg_Plain();
void fg_Need(DMibStaticStorage CDescription const *_p);
void fg_NeedInt(DMibStaticStorage int const *_p);
void fg_NeedChar(DMibStaticStorage char const *_p);
void fg_NeedRef(DMibStaticStorage CDescription const &_r);
void fg_Default(DMibStaticStorage CDescription const *_p = &gc_Description); // C a default argument
void fg_DefaultBad(DMibStaticStorage CDescription const *_p = fg_Plain()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void fg_Slot(CDescription const *&_rp);
void fg_SlotConst(CDescription const *const &_rp);
CDescription const *addressof(CDescription const &);

struct COperation
{
	DMibStaticStorage CDescription const *m_pDescription = nullptr;
	int m_Count = 0;
};

struct CHolder
{
	CHolder(CDescription const *_p) : m_pDescription(_p) {} // W a member initializer not proven
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
	CHolder() : m_pDescription(&gc_Description) {} // C
	DMibStaticStorage CDescription const *m_pDescription = &g_Description; // C a default member initializer
};

DMibStaticStorage CDescription const *fg_Returns(bool _b)
{
	if (_b)
		return &g_Array[1]; // C a part of a static variable
	CDescription Local;
	return &Local; // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_Returns' is declared to give what has static storage dur{{.*}}
}

void fg_Proven(bool _b, DMibStaticStorage CDescription const *_pGiven, COperation &_Operation)
{
	fg_Need(nullptr);                       // C null
	fg_Need(&gc_Description);               // C the address of a static variable
	fg_NeedRef(gc_Description);             // C a reference to one
	fg_NeedChar("Literal");                 // C a string literal
	fg_NeedInt(&gc_Description.m_Array[1]); // C a part of one
	fg_Need(&g_Array[0] + 1);               // C a proven pointer stepped by a number
	fg_NeedInt(&_pGiven->m_Id);             // C a part of what an annotated pointer points to
	fg_NeedRef(*_pGiven);                   // C what it points to
	fg_Need(_pGiven);                       // C an annotated parameter
	fg_Need(_Operation.m_pDescription);     // C an annotated member, on any object
	fg_Need(g_pStatic);                     // C an annotated variable
	fg_Need(fg_Static());                   // C a call annotated alike
	fg_Need(_b ? &gc_Description : nullptr); // C a conditional
	fg_Need((fg_Plain(), &gc_Description)); // C a comma
	fg_Need(NMib::fg_Move(_pGiven));        // C a recognised move
	fg_Need(__builtin_addressof(gc_Description)); // C clang's addressof
	CDescription const *pLocal = &gc_Description;
	if (_b)
		pLocal = _pGiven;
	fg_Need(pLocal);                        // C a tracked local whose reaching values are proven
	pLocal += 1;
	fg_Need(pLocal);                        // C stepped by a number
	[pLocal] { fg_Need(pLocal); }();        // C a by-copy capture
	[&pLocal] { fg_Need(pLocal); }();       // C by reference, in place: the local
	_Operation.m_pDescription = &gc_Description; // C assigned
	_Operation.m_pDescription += 1;         // C stepped
	COperation Aggregate{&gc_Description, 1}; // C aggregate initialization
	COperation Designated{.m_pDescription = nullptr}; // C
	fg_SlotConst(_Operation.m_pDescription); // C the slot given as const
	fg_Default();                           // C
	(void)Aggregate;
	(void)Designated;
}

void fg_Unproven(bool _b, CDescription const *_pUnknown, COperation &_Operation, DMibStaticStorage CDescription const *_pGiven)
{
	CDescription Local;
	fg_Need(&Local);                        // W a local
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need(_pUnknown);                     // W a parameter not annotated
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need(fg_Plain());                    // W a call not annotated
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need(&tl_Description);               // W thread_local
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need(&g_rDescription);               // W a reference variable says nothing of what it refers to
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need(addressof(gc_Description));     // W a function named addressof isn't clang's
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need([] { return &gc_Description; }()); // W what an in-place lambda gives is a boundary
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need(_b ? &Local : &gc_Description); // W an arm not proven
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_Need(const_cast<CDescription *>(_pGiven)); // W a cast that removes const
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	CDescription const *pLocal = &gc_Description;
	CDescription const *&rpLocal = pLocal;
	rpLocal = &Local;
	fg_Need(pLocal);                        // W a local that isn't tracked
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	[pLocal = _pGiven]() mutable { fg_Need(pLocal); }(); // W a capture of a mutable lambda
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	_Operation.m_pDescription = _pUnknown;  // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
	COperation Aggregate{&Local, 1};        // W aggregate initialization
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
	fg_Slot(_Operation.m_pDescription);     // W the slot given where it can be changed
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
	auto **ppSlot = &_Operation.m_pDescription; // W a pointer to the slot stored
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
	auto fKeep = [&_pGiven] { return _pGiven; }; // W captured by reference in a closure that leaves
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pGiven' is declared to point to what has static storage du{{.*}}
	CDescription const *COperation::*pMember = &COperation::m_pDescription; // W a pointer to an annotated member
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a pointer to 'm_pDescription', a member declared to point to{{.*}}
	(void)Aggregate;
	(void)ppSlot;
	(void)fKeep;
	(void)pMember;
}

CDescription const *&fg_ReturnsSlot(COperation &_Operation)
{
	return _Operation.m_pDescription; // W returned as a slot that isn't const
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_pDescription' is declared to point to what has static sto{{.*}}
}

// Templates: verified in what clang instantiated, never as written; the
// member bodies of a class template are verified in each instantiation.
template <typename T> struct TCStaticHolder
{
	void f_Set(T const *_p)
	{
		m_p = _p; // W in its instantiation: a parameter not annotated
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_p' is declared to point to what has static storage duratio{{.*}}
	}
	void f_SetStatic()
	{
		m_p = &gc_Description; // C
	}
	void f_NeverCalled(T const *_p)
	{
		m_p = _p; // C never instantiated
	}
	DMibStaticStorage T const *m_p = nullptr;
};
void fg_InstantiateStatic(TCStaticHolder<CDescription> &_Holder, CDescription const *_p)
{
	_Holder.f_Set(_p);
	_Holder.f_SetStatic();
}
