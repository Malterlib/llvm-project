// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-coroutine-actor-reference %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Assignment 41, the members that never change (CONTRACTS.md §2.1, §2.2; SOLVER.md §9j): every cell of CONTRACTS.md
// §2.1 (const members) and §2.2 (DMibSetInConstructor), as run on the old engine in Assignment 40 item 2 (a)
// (tools/a40-cells/cells.cpp); `// W` / `// C` is the text's verdict. The new engine reports what the old one does, and
// the const-removing casts in const member functions (decision D1).
#include "malterlib-concurrency.h"
using NMib::fg_Move;
template <typename T> struct TCVector { T *begin(); T *end(); T const *begin() const; T const *end() const; T &operator [] (int); T const &operator [] (int) const; void f_Clear(); T &f_Insert(T const &); int f_GetLen() const; };
struct CBox { int m_X = 0; int *m_pX = nullptr; mutable int m_Mutable = 0; void f_Set(int _X) { m_X = _X; } int f_Get() const { return m_X; } int &f_Ref(); int const &f_Ref() const; };
inline int g_I;
inline int *g_pI;
inline CBox *g_pBox;
inline CBox const *g_pConstBox;
int fg_Read(int const &);
void fg_Change(int &);
void fg_ChangeBox(CBox &);
template <typename F> void fg_Later(F _f);
TCFuture<int> fg_Wait();
union UData { int m_I; float m_F; };
struct CBase : CActor { DMibSetInConstructor int m_Base = 0; CBase() { m_Base = 1; } CBase(int _I) : m_Base(_I) {} void f_BaseSet() { m_Base = 2; } };
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:135: warning: 'm_Base' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:135: warning: 'm_Base' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
struct CActorA : CBase
{
	int const m_Const = 1;
	CBox const m_ConstBox;
	DMibSetInConstructor int m_Set = 0;
	DMibSetInConstructor CBox m_Box;
	DMibSetInConstructor int *m_pSet = nullptr;
	DMibSetInConstructor TCVector<int> m_Vec;
	DMibSetInConstructor mutable int m_MutableSet = 0;
	DMibSetInConstructor UData m_Union;
	DMibSetInConstructor int m_Defaulted = 7;
	int m_Plain = 0;

	CActorA() { m_Set = 1; m_Box.f_Set(2); m_pSet = &g_I; m_Vec.f_Clear(); m_Union.m_I = 1; } // C constructor stores
	CActorA(int _I) : CActorA() { m_Set = _I; } // C a delegating constructor
	CActorA(long) : CBase(1) { m_Base = 3; } // W a base's member set in a derived constructor
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:29: warning: 'm_Base' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:29: warning: 'm_Base' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	~CActorA() { m_Set = 0; m_Vec.f_Clear(); } // C the destructor
	CActorA(char) { fg_Later([this] { m_Set = 5; }); } // W a lambda made in the constructor that runs later
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CActorA(short) { [this] { m_Set = 5; }(); } // C an in-place lambda in the constructor
	CActorA(float, CActorA &_Other) { _Other.m_Set = 1; } // W another object in a constructor
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:36: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CActorA(double) { g_pI = &m_Set; } // W a view that leaves, in a constructor
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:20: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:20: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	CActorA(unsigned) { fg_Change(m_Set); } // C a change while constructing (a declared callee)

	// (1) a store outside the constructors and the destructor.
	void f_W_Store() { m_Set = 2; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:21: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_W_Compound() { m_Set += 2; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:24: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:24: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_C_Read() { g_I = m_Set; } // C
	void f_W_Increment() { ++m_Set; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:25: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:25: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// (2) a non-const view formed and kept.
	void f_W_ViewStored() { g_pI = &m_Set; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:26: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:26: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_W_ViewLocalWritten() { int &r = m_Set; r = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:48: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:48: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_C_ViewLocalRead() { int &r = m_Set; g_I = r; } // C (A5: a use of the view, a read)
	void f_C_ConstView() { int const &r = m_Set; g_I = r; } // C (A2)
	void f_W_ViewToCallee() { fg_Change(m_Set); } // W (a non-const reference parameter)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_C_ViewToConstCallee() { g_I = fg_Read(m_Set); } // C (A2)
	void f_W_PartView() { g_pI = &m_Box.m_X; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:24: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:24: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_W_ClosureLeaves() { fg_Later([&] { m_Set = 1; }); } // W (a by-reference capture of a closure that leaves)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:44: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// (3) const_cast.
	void f_W_ConstCast() { const_cast<int &>(m_Const) = 2; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:25: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:25: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
	void f_C_ConstCastRead() { g_I = const_cast<int &>(m_Const); } // C (only read)
	void f_W_ConstCastSet() const { const_cast<int &>(m_Set) = 2; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_W_ConstCastBox() { const_cast<CBox &>(m_ConstBox).m_X = 1; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'm_ConstBox' is const, which coroutines rely on to keep what they look up in it across sus{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_ConstBox' is const, which coroutines rely on to keep what they look up in it across sus{{.*}}
	void f_C_ConstBoxMutable() { m_ConstBox.m_Mutable = 1; } // C (a mutable member of a const member)
	void f_C_ConstBoxPointee() { *m_ConstBox.m_pX = 1; } // C (re-pointed through a pointer it holds)
	void f_W_CStyleCast() { (int &)m_Const = 2; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:26: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:26: warning: 'm_Const' is const, which coroutines rely on to keep what they look up in it across suspen{{.*}}
	// (4) a member function that could change it.
	void f_W_NonConstCall() { m_Box.f_Set(3); } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:28: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:28: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_C_ConstCall() { g_I = m_Box.f_Get(); } // C
	void f_C_OwnerTwin() { g_I = m_Vec[0]; } // C (A3: a declared owner's accessor with a const twin, read)
	void f_W_OwnerTwinWritten() { m_Vec[0] = 1; } // W (A3: the view written)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_W_OwnerClear() { m_Vec.f_Clear(); } // W (no view: a change)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:26: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:26: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_W_BoxToFree() { fg_ChangeBox(m_Box); } // W (A4: no const twin)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:25: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:25: warning: 'm_Box' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_C_RangeFor() { for (int x : m_Vec) g_I += x; } // C (A6 by value)
	void f_W_RangeForRef() { for (int &x : m_Vec) x = 0; } // W (A6 by non-const reference, written)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:48: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:48: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// (5) a move from it.
	void f_W_Move() { TCVector<int> v = fg_Move(m_Vec); (void)v; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:38: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:38: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_W_MoveToConst() { g_I = fg_Read(fg_Move(m_Set)); } // W (the xvalue rule)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:41: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	void f_C_Copy() { TCVector<int> v = m_Vec; (void)v; } // C
	// (6) mutable.
	void f_W_MutableSet() const { m_MutableSet = 1; } // W (annotated and mutable: still a change)
	void f_C_MutableOfConst() const { m_ConstBox.m_Mutable = 2; } // C
	// (7) a union.
	void f_W_UnionMember() { m_Union.m_I = 3; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:27: warning: 'm_Union' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:27: warning: 'm_Union' is declared to change only while its object is made (DMibSetInConstructor), but {{.*}}
	void f_C_UnionRead() { g_I = m_Union.m_I; } // C
	// (8) a base's member.
	void f_W_BaseMember() { m_Base = 4; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:26: warning: 'm_Base' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:26: warning: 'm_Base' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	// (9) a pointer member: the member itself versus what it designates.
	void f_W_PointerRepointed() { m_pSet = nullptr; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:32: warning: 'm_pSet' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:32: warning: 'm_pSet' is declared to change only while its object is made (DMibSetInConstructor), but i{{.*}}
	void f_C_PointerPointee() { *m_pSet = 1; } // C (what it designates isn't the member)
	// (10) default member initializers: m_Defaulted given its value only there.
	void f_C_DefaultedRead() { g_I = m_Defaulted; } // C
	// (11) a default argument defaulted to it (only a static member can be: none of these).
	// (12) the holder replaced.
	void f_W_Holder(CActorA const &_Other) { (void)_Other; } // (placeholder: a defaulted assignment is deleted with const members)
	// (13) a pointer to the member.
	void f_W_PointerToMember() { auto p = &CActorA::m_Set; (void)p; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:41: warning: a pointer to 'm_Set', a member declared DMibSetInConstructor, is taken here, through which{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:41: warning: a pointer to 'm_Set', a member declared DMibSetInConstructor, is taken here, through which{{.*}}
	// (14) a coroutine.
	TCFuture<int> f_W_Coroutine() { co_await fg_Wait(); m_Set = 1; co_return 0; } // W
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:54: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:54: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	TCFuture<int> f_C_CoroutineRead() { co_await fg_Wait(); co_return m_Set; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:58: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
	// (15) a coroutine constructor-like factory: setting it on the object it made.
	static TCFuture<int> fs_W_Factory() { CActorA *pMade = new CActorA(); pMade->m_Set = 3; co_return 0; } // W (not This)
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:72: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:72: warning: 'm_Set' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
};
// The stable credit (coroutine-actor-reference): a pointer into a member held across a suspension.
struct CActorB : CActor
{
	TCVector<int> const m_ConstVec;
	DMibSetInConstructor TCVector<int> m_SetVec;
	TCVector<int> m_PlainVec;
	TCFuture<int> f_C_ConstAcross() { int const *p = &m_ConstVec[0]; co_await fg_Wait(); co_return *p; } // C stable
	TCFuture<int> f_C_SetAcross() { int const *p = &m_SetVec[0]; co_await fg_Wait(); co_return *p; } // C stable (fixed path)
	TCFuture<int> f_W_PlainAcross() { int const *p = &m_PlainVec[0]; co_await fg_Wait(); co_return *p; } // W not stable
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:98: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:98: warning: 'p' refers into the data of the actor and is used after a suspension, during which other c{{.*}}
};
