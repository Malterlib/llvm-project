#pragma once
// The third audit of DMibActorEntriesOf (Assignment 29): its hand header, the declarations its F-A and F-B cases use.
#include "malterlib-actor-phase.h"
#include <utility>
#include <initializer_list>

// The second audit's hand header. CEntry has a base and a derived class; TCPool is Member; TIC intrusive; TPC pointer.
struct CEntryBase { int m_Base = 0; };
struct CEntry : CEntryBase { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
struct CDerivedEntry : CEntry {};
inline CEntry g_Foreign;
inline CDerivedEntry g_ForeignD;
inline CEntryBase g_ForeignB;
namespace std
{
	template <class T> constexpr T const &as_const(T &_t) noexcept { return _t; }
	template <class T, class U = T> T exchange(T &_o, U &&_n) { T Old = std::move(_o); _o = std::forward<U>(_n); return Old; }
	template <class F, class O> decltype(auto) invoke(F &&_f, O &&_o) { return (static_cast<O &&>(_o).*_f)(); }
}
namespace NP
{
	template <typename T> struct TCPool
	{
		struct CIterator { T &operator * () const; T *operator -> () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; explicit operator bool () const; };
		T &f_InsertLast();
		T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
		T const *f_GetFirst() const;
		T *f_FindKey(int _Key);
		T const *f_FindKey(int _Key) const;
		T &operator [] (int _i);
		T const &operator [] (int _i) const;
		CIterator begin();
		CIterator end();
		CIterator f_GetIterator();
	};
	template <typename T> struct DMibIntrusiveCollection TCIntrusive
	{
		using value_type = T;
		T *f_Pop();
		T *f_GetFirst();
		T const *f_GetFirst() const;
		T &f_FrontRef();
		T const &f_FrontRef() const;
		void f_InsertLast(T *_p);
		void f_InsertLastRef(T &_r);
		void f_InsertAfter(T *_pAnchor, T *_p);
		void f_Clear();
		void f_Remove(T *_p);
		void f_SwapIn(T *_p);
		void f_PopInto(T *&_rp);
		T *&f_FirstSlot();
		T *const &f_FirstSlot() const;
		T **f_FirstSlotPointer();
		T *const *f_FirstSlotPointer() const;
		TCIntrusive &f_Self();
		TCIntrusive const &f_Self() const;
		TCIntrusive *f_SelfPointer();
		TCIntrusive const *f_SelfPointer() const;
		int f_Count() const;
		struct CIterator { T &operator * () const; T *operator -> () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; explicit operator bool () const; };
		struct CConstIterator { T const &operator * () const; CConstIterator &operator ++ (); bool operator != (CConstIterator const &) const; };
		CIterator begin();
		CIterator end();
		CConstIterator begin() const;
		CConstIterator end() const;
		CIterator f_GetIterator();
		TCIntrusive() = default;
		TCIntrusive(T *_pFirst);
		TCIntrusive &operator = (TCIntrusive const &);
		TCIntrusive &operator += (T *_p);
		TCIntrusive &operator << (T *_p);
	};
	template <typename T> struct TCPointers
	{
		using value_type = T *;
		T *f_Pop();
		T *&f_Slot(int);
		T *const &f_Slot(int) const;
		T **f_SlotPointer(int);
		T *const *f_SlotPointer(int) const;
		T *f_Get(int) const;
		void f_Insert(T *_p);
		void f_InsertRef(T *const &_p);
		void f_InsertMove(T *&&_p);
		void f_Clear();
		void f_SetLen(int _Len);
		void f_InsertDefault();
		TCPointers &f_Self();
		TCPointers const &f_Self() const;
		TCPointers &operator += (T *_p);
		struct CIterator { T *&operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		struct CConstIterator { T *const &operator * () const; CConstIterator &operator ++ (); bool operator != (CConstIterator const &) const; };
		CIterator begin();
		CIterator end();
		CConstIterator begin() const;
		CConstIterator end() const;
		TCPointers() = default;
		TCPointers(T *_pFirst);
	};
	// A pointer-form map whose elements are pairs (key, mapped pointer).
	template <typename K, typename T> struct TCPairMap
	{
		using key_type = K;
		using mapped_type = T *;
		struct value_type { K first; T *second; };
		T *&operator [] (K const &_Key);
		T *const *f_FindEqual(K const &_Key) const;
		T **f_FindEqual(K const &_Key);
		struct CIterator { value_type &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		struct CConstIterator { value_type const &operator * () const; CConstIterator &operator ++ (); bool operator != (CConstIterator const &) const; };
		CIterator begin();
		CIterator end();
		CConstIterator begin() const;
		CConstIterator end() const;
		void f_Clear();
	};
}
typedef NP::TCPool<CEntry> TPool;
typedef NP::TCIntrusive<CEntry> TIC;
typedef NP::TCPointers<CEntry> TPC;
typedef NP::TCPairMap<int, CEntry> TPM;
void fg_Use(CEntry *_p);
bool fg_B();
void fg_Nop();
TCFuture<int> fg_Wait();
template <class T> void fg_KeepRef(T &_r);
template <class T> void fg_KeepPtr(T *_p);
template <class T> T &fg_IdRef(T &_r) { return _r; }
inline CEntry *g_pAny = nullptr;
// The third audit's additions.
namespace std
{
	template <class To, class From> To bit_cast(From const &_f) noexcept { return __builtin_bit_cast(To, _f); }
	template <class T> T *launder(T *_p) noexcept { return __builtin_launder(_p); }
}
CEntry **fg_OpaqueUnconst(CEntry *const *_p);
CEntry *&fg_OpaqueUnconstRef(CEntry *const &_r);
TIC *fg_OpaqueUnconstTIC(TIC const *_p);
inline CEntry **fg_VisibleUnconst(CEntry *const *_p) { return const_cast<CEntry **>(_p); }
template <class T> T *fg_TUnconst(T const *_p) { return const_cast<T *>(_p); }
template <class T> T &fg_TUnconstRef(T const &_r) { return const_cast<T &>(_r); }
CEntry *const *fg_ConstSlot();
CEntry *const &fg_ConstSlotRef();
void fg_TakeSlot(CEntry **_p);
typedef unsigned long TUPtr;
