// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-54: a const accessor that returns a writable slot pointer or iterator. (lines marked // W must warn, // C must stay clean)
#pragma once
#include "malterlib-actor-phase.h"
struct CEntry { int m_Client = 0; };
namespace NE
{
	template <typename T> struct TCPool { T &f_InsertLast(); T *f_GetFirst(); T *f_Get(); T &operator [] (int); };
	template <typename T> struct TCFree { T *f_Pop(); void f_InsertLast(T *_p); };
	template <typename T> struct TCIndex { T &operator [] (int); T const &operator [] (int) const; T &f_Get(int); T const &f_Get(int) const; void f_Insert(T const &); };
}
inline CEntry g_Foreign;
template <class T> struct TCShallow
{
	using value_type = T *;
	T *&f_Slot(int);
	T *const &f_Slot(int) const;
	T **f_Data() const;
	struct CIterator { T *&operator * () const; };
	CIterator begin() const;
};
struct CState : CPhaseActor
{
	void f_X(CEntry *_pForeign)
	{
		mp_Index.f_Slot(0) = _pForeign; // C (round 361: the annotation is refused at the declaration, a const member gives a slot; nothing is verified through it)
		*mp_Index.f_Data() = _pForeign; // C (round 361: the annotation is refused at the declaration, a const member gives a slot; nothing is verified through it)
		*mp_Index.begin() = _pForeign; // C (round 321 rewrite: limits: a const member function is a read)
	}
	DMibActorEntries(Destroy) NE::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCShallow<CEntry> mp_Index; // W (round 361): `T **f_Data() const` gives a slot
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_Index' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but its class ha{{.*}}
};
