// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 29 (A): the old engine's const condition at a view's formation, made exact in two places. (1) The hidden
// range of a range-for over an annotated collection is const only when the range is const or the loop variable holds
// by value, loaded from the element itself, what the collection stores (the old engine's `storedByValue`): a converted
// loop variable, one deduced or converted from an iterator that gives a value or a proxy, a sliced element and a
// structured binding by reference are views formed at the range. (2) The old engine reports a use it climbed to
// through more than 32 parents; so the condition is not met past that depth. Every line reported here is reported by
// the old engine too (on the same line).
#include "malterlib-actor-phase.h"
struct CEntryBase { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
struct CEntry : CEntryBase {};
struct CProxy { CEntry *m_p; operator CEntry *() const; };
template <typename T> struct TCPool { T *f_GetFirst(); };
template <typename T> struct DMibIntrusiveCollection TCFree
{
	using value_type = T;
	struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
	CIterator begin();
	CIterator end();
	void f_InsertLast(T *_p);
};
template <typename T> struct TCPointers
{
	using value_type = T *;
	struct CIterator { T *&operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
	CIterator begin();
	CIterator end();
};
template <typename T> struct TCByValue
{
	using value_type = T *;
	struct CIterator { T *operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
	CIterator begin();
	CIterator end();
};
template <typename T> struct TCProxied
{
	using value_type = T *;
	struct CIterator { CProxy operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
	CIterator begin();
	CIterator end();
};
void fg_Use(void const *);
bool fg_B();
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) TCPointers<CEntry> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) TCByValue<CEntry> mp_ByValue;
	DMibActorEntriesOf(mp_Pool) TCProxied<CEntry> mp_Proxied;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	CEntry *mp_pOther = nullptr;
	void c01() { for (CEntry *p : mp_Ptrs) fg_Use(p); } // element-pointer (control)
	void c02() { for (void *p : mp_Ptrs) fg_Use(p); } // converted-void
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:30: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c03() { for (void const *p : mp_Ptrs) fg_Use(p); } // converted-void-const
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c04() { for (bool b : mp_Ptrs) fg_Use(&b); } // converted-bool
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c05() { for (CEntryBase *p : mp_Ptrs) fg_Use(p); } // converted-base
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c06() { for (auto p : mp_Ptrs) fg_Use(p); } // auto-element (control)
	void c07() { for (auto p : mp_ByValue) fg_Use(p); } // auto-by-value-deref
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_ByValue' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what{{.*}}
	void c08() { for (CEntry *p : mp_ByValue) fg_Use(p); } // element-by-value-deref
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_ByValue' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what{{.*}}
	void c09() { for (auto p : mp_Proxied) fg_Use(&p); } // auto-proxy
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Proxied' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:29: warning: 'mp_Proxied' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what{{.*}}
	void c10() { for (CEntry *p : mp_Proxied) fg_Use(p); } // converted-from-proxy
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'mp_Proxied' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what{{.*}}
	void c11() { for (auto e : mp_Free) fg_Use(&e); } // intrusive-auto-copy (control)
	void c12() { for (CEntryBase e : mp_Free) fg_Use(&e); } // intrusive-sliced
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c13() { for (auto [v, l] : mp_Free) fg_Use(&v); } // intrusive-structured-binding
	void c14() { for (auto &[v, l] : mp_Free) fg_Use(&v); } // intrusive-structured-binding-reference
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:35: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c15() { for (auto const &[v, l] : mp_Free) fg_Use(&v); } // intrusive-structured-binding-const-reference
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:41: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c16() { for (CEntry *const &p : mp_Ptrs) fg_Use(p); } // const-reference
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c17() { for (auto &&p : mp_ByValue) fg_Use(p); } // forwarding-reference-by-value-deref
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'mp_ByValue' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:31: warning: 'mp_ByValue' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what{{.*}}
	void c19() { for (CEntryBase &e : mp_Free) fg_Use(&e); } // intrusive-base-reference
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c20() { for (CEntryBase const &e : mp_Free) fg_Use(&e); } // intrusive-base-const-reference
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where what is{{.*}}
	void c21() { for (CEntry const *p : mp_Ptrs) fg_Use(p); } // converted-to-const-pointee
	void c22() { for (auto const p : mp_Ptrs) fg_Use(p); } // auto-const-element
	// The old engine reports a view it has climbed to through more than 32 parents, whatever the use.
	void d01() { CEntry *const &r = ((((((((((((((((((((((((((((((((mp_pCur)))))))))))))))))))))))))))))))); (void)r; } // C 32 parentheses
	void d02() { CEntry *const &r = (((((((((((((((((((((((((((((((((mp_pCur))))))))))))))))))))))))))))))))); (void)r; } // W 33 parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void d03() { CEntry *const *p = &(((((((((((((((((((((((((((((((((mp_pCur))))))))))))))))))))))))))))))))); (void)p; } // W 33 parentheses
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
	void d04() { CEntry *l = (((((((((((((((((((((((((((((((((mp_pCur))))))))))))))))))))))))))))))))); (void)l; } // C 33 parentheses, loaded: consumed
	void d05() { CEntry *const &r = (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? mp_pCur : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther); (void)r; } // C 16 conditionals
	void d06() { CEntry *const &r = (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? (fg_B() ? mp_pCur : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther) : mp_pOther); (void)r; } // W 17 conditionals
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or given here where wh{{.*}}
};
