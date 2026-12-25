// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A class with a member declared DMibOwnedPart is an owner of what that member points to, whatever its shape (a template whose
// parameter is the pointer type or the pointee, a class that declares its members only): a member function declared
// DMibReleasesOwned gives up what it owned, which no longer ends with the owner. One that merely gives the pointer still gives
// a view of what ends with the owner. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CKey;
void fg_Free(CKey *_pKey);
CKey *fg_NewKey();
template <typename t_CPointer>
struct TCOwnerA
{
	TCOwnerA(t_CPointer _p) : m_p(_p) {}
	~TCOwnerA() { if (m_p) fg_Free(m_p); }
	DMibReleasesOwned t_CPointer f_Steal() { auto p = m_p; m_p = nullptr; return p; }
	t_CPointer f_Get() const { return m_p; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	DMibOwnedPart t_CPointer m_p;
};
template <typename t_CType>
struct TCOwnerB
{
	TCOwnerB(t_CType *_p) : m_p(_p) {}
	DMibReleasesOwned t_CType *f_Steal();
	DMibOwnedPart t_CType *m_p;
};
struct COwnerC
{
	COwnerC(CKey *_p) : m_p(_p) {}
	~COwnerC();
	DMibReleasesOwned CKey *f_Detach();
	CKey *f_Peek() const;
	DMibOwnedPart CKey *m_p;
};
CKey *fg_A() { TCOwnerA<CKey *> Key(fg_NewKey()); return Key.f_Steal(); } // C: a pointer type parameter
CKey *fg_B() { TCOwnerB<CKey> Key(fg_NewKey()); return Key.f_Steal(); } // C: a pointee type parameter
CKey *fg_C() { COwnerC Key(fg_NewKey()); return Key.f_Detach(); } // C: a class
CKey *fg_Get() { TCOwnerA<CKey *> Key(fg_NewKey()); return Key.f_Get(); } // W: not released
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'Key' ends with its scope, but a view of it (its address, a reference to it or to a p{{.*}}
CKey *fg_Peek() { COwnerC Key(fg_NewKey()); return Key.f_Peek(); } // W: not released
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'Key' ends with its scope, but a view of it (its address, a reference to it or to a p{{.*}}
