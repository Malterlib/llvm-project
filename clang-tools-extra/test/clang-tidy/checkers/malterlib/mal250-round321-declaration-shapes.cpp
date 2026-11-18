// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 321 DECLARATION shapes D01-D07 and V64: where an annotation is reported at its declaration (a virtual base shared through non-virtual edges, value_type of two bases, a map key, an unresolved name on a result, DMibStaticStorage on a variable or a function result that isn't a pointer, a parameter after a pack, an anonymous struct in a union, a reference parameter of a member function of an actor) (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CEntry { int m_Value = 0; };
template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T &operator [] (int); };
template <typename T> struct TCFree { using value_type = T *; T *f_Pop(); void f_InsertLast(T *_p); };

// D01: a shared virtual base through non-virtual edges.
struct CStore { DMibActorEntries(Destroy) TCPool<CEntry> pool; };
struct CLeft : virtual CStore {};
struct CRight : virtual CStore {};
struct CDiamond : CPhaseActor, CLeft, CRight
{
	DMibActorEntriesOf(pool) TCFree<CEntry> free; // C
};
// Two non-virtual subobjects: ambiguous.
struct CLeft2 : CStore {};
struct CRight2 : CStore {};
struct CTwice : CPhaseActor, CLeft2, CRight2
{
	DMibActorEntriesOf(pool) TCFree<CEntry> free; // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'free' is declared to hold entries of 'pool' (DMibActorEntri{{.*}}
};

// D02: conflicting value_type aliases in two bases, both orders.
struct CBaseEntries { using value_type = CEntry *; };
struct CBaseInts { using value_type = int; };
struct CConflictA : CBaseEntries, CBaseInts { void f_Put(CEntry *); };
struct CConflictB : CBaseInts, CBaseEntries { void f_Put(CEntry *); };
// D03: a map key, by key_type and by position.
template <class K, class V> struct TCKeyMap { using key_type = K; K f_FirstKey(); };
template <class K, class V> struct TCPlainMap { K f_FirstKey(); };
struct CSecond : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> pool;
	DMibActorEntriesOf(pool) CConflictA conflictA; // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'conflictA' is declared to hold entries of 'pool' (DMibActor{{.*}}
	DMibActorEntriesOf(pool) CConflictB conflictB; // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'conflictB' is declared to hold entries of 'pool' (DMibActor{{.*}}
	DMibActorEntriesOf(pool) TCKeyMap<CEntry *, int> keyMap; // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'keyMap' is declared to hold entries of 'pool' (DMibActorEnt{{.*}}
	DMibActorEntriesOf(pool) TCPlainMap<CEntry *, int> plainMap; // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'plainMap' is declared to hold entries of 'pool' (DMibActorE{{.*}}
	DMibActorEntriesOf(pool) TCPlainMap<int, CEntry *> valueMap; // W (nothing tells which parameter is the key)
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'valueMap' is declared to hold entries of 'pool' (DMibActorE{{.*}}
	DMibActorEntriesOf(pool) TCKeyMap<int, CEntry *> toldMap; // C (key_type tells)
	// D04: an unresolved name on a result.
	DMibActorEntriesOf(missing) CEntry *f_Missing(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'f_Missing' is declared to give entries of 'missing' (DMibAc{{.*}}
	DMibActorEntriesOf(pool) CEntry *f_Found(); // C
};

// D05: DMibStaticStorage on a variable or a function result.
struct CView { int *m_p; };
DMibStaticStorage int g_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'g_Value' is declared to point to what has static storage du{{.*}}
DMibStaticStorage CView g_View{}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'g_View' is declared to point to what has static storage dur{{.*}}
DMibStaticStorage int *g_pValue = &g_Value; // C
DMibStaticStorage int fg_Int(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'fg_Int' is declared to point to what has static storage dur{{.*}}
DMibStaticStorage int *&fg_SlotRef(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'fg_SlotRef' is declared to point to what has static storage{{.*}}
DMibStaticStorage CView fg_GetView(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'fg_GetView' is declared to point to what has static storage{{.*}}
DMibStaticStorage int const *fg_Pointer(); // C
DMibStaticStorage int const &fg_Reference(); // C

// D06: a parameter after a pack.
template <class... Ts, class T> void fg_AfterPack(Ts *..., DMibStaticStorage T *_p) {}
template <class... Ts> void fg_OnPack(DMibStaticStorage Ts *..._p, int *_pLast) {}
inline int g_Global;
void fg_Packs()
{
	int Local;
	fg_AfterPack<int, int>(&g_Global, &g_Global, &Local); // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	fg_AfterPack<int, int>(&Local, &Local, &g_Global); // C
	fg_OnPack<int>(&g_Global, &Local); // C
	fg_OnPack<int>(&Local, &g_Global); // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_p' is declared to point to what has static storage duratio{{.*}}
}

// D07: a member of an anonymous struct in a union.
union UStorage
{
	struct
	{
		DMibStaticStorage int const *m_pStatic; // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_pStatic' is declared to point to what has static storage {{.*}}
	};
	int m_Int;
};

// V64: a reference parameter of a member function of an actor.
struct CApp : CActor
{
	void f_Ref(DMibStaticStorage int const &_Value); // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_Value' is declared to point to what has static storage dur{{.*}}
	void f_Pointer(DMibStaticStorage int const *_pValue); // C
	DMibStaticStorage static int const *fs_Relay(DMibStaticStorage int const &_Value) { return &_Value; } // C
};
struct CPlain
{
	void f_Ref(DMibStaticStorage int const &_Value); // C
};
