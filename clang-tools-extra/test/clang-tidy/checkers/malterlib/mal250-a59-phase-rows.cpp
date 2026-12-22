// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rows, sinks 1 to 3 of
// the map kind: a removal, a consumption by declaration or an end of a member
// declared DMibActorEntries, designated by whatever the solver follows (the
// member, `this->`, a reference or pointer local, a conditional, `+ 0`, a
// local array, a cast to its own type, a pointer re-pointed on a path, an
// in-place or generic lambda, a closure's `this`), judged by the function's
// phases on the own object; the constructor and destructor on what they hold
// by value (also a moved holder's member, F-B), not through an owning
// pointer. W: reported, C: not.
#include "malterlib-actor-phase.h"

namespace NMib
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &&_Value);
	template <typename t_CType>
	void fg_Swap(t_CType &_Left, t_CType &_Right);
}
namespace NPh
{
	using NMib::fg_Move;
	using NMib::fg_Swap;
	template <typename t_CType>
	t_CType const &fg_Const(t_CType const &_Value);
	struct CMapSet {};
	struct CE { int m_V = 0; };
	template <typename t_CKey, typename t_CValue>
	struct TCMap
	{
		using CKey = t_CKey;
		using CValue = t_CValue;
		struct CIterator
		{
			explicit operator bool () const;
			t_CValue &operator * () const;
			t_CValue *operator -> () const;
			CIterator &operator ++ ();
			void f_Remove();
		};
		struct CIteratorDestructive
		{
			explicit operator bool () const;
			void operator ++ ();
		};
		struct CEntries
		{
			CEntries(TCMap &_Map) : mp_Map(_Map) {}
			CIterator f_GetIterator() { return mp_Map.f_GetIterator(); }
		protected:
			TCMap &mp_Map;
		};
		struct CEntriesDestructive
		{
			CIteratorDestructive f_GetIterator();
		};
		TCMap();
		TCMap(TCMap &&_Other);
		TCMap(TCMap const &_Other);
		~TCMap();
		TCMap &operator = (TCMap &&_Other);
		TCMap &operator = (TCMap const &_Other);
		t_CValue &operator [] (t_CKey const &_Key);
		t_CValue *f_FindEqual(t_CKey const &_Key);
		t_CValue const *f_FindEqual(t_CKey const &_Key) const;
		bool f_Remove(t_CKey const &_Key);
		void f_Clear();
		int f_GetLen() const;
		CIterator f_GetIterator();
		CIteratorDestructive f_GetIteratorDestructive() &&;
		CEntries f_Entries() &;
		CEntriesDestructive f_Entries() &&;
		template <typename tf_CThis>
		TCMap f_Xor(this tf_CThis &&_This, TCMap const &_Right);
		TCMap &operator -= (TCMap const &_Other);
		TCMap &operator += (TCMap const &_Other);
		TCMap operator - (TCMap const &_Other) const;
		template <typename tf_FVisit>
		void f_ForEach(tf_FVisit &&_fVisit);
		virtual void f_Visit();
	};
	template <typename t_CKey>
	struct TCSet : TCMap<t_CKey, CMapSet>
	{
	};
	template <typename t_CKey, typename t_CValue>
	struct TCMapWithPool : TCMap<t_CKey, t_CValue>
	{
	};
	template <typename t_CData>
	struct TCLinkedList
	{
		using CData = t_CData;
		struct CIterator
		{
			explicit operator bool () const;
			t_CData &operator * () const;
			t_CData *operator -> () const;
			void operator ++ ();
			void f_Remove();
		};
		TCLinkedList();
		TCLinkedList(TCLinkedList &&_Other);
		TCLinkedList(TCLinkedList const &_Other);
		~TCLinkedList();
		TCLinkedList &operator = (TCLinkedList &&_Other);
		TCLinkedList &operator = (TCLinkedList const &_Other);
		t_CData &f_Insert(t_CData const &_Data);
		t_CData &f_GetFirst();
		void f_Remove(t_CData &_Data);
		void f_InsertAfter(t_CData *_pToLink, t_CData *_pAfter);
		void f_Clear();
		int f_GetLen() const;
		CIterator f_GetIterator();
		template <typename tf_FVisit>
		void f_ForEach(tf_FVisit &&_fVisit);
	};
	template <typename t_CData>
	struct TCVector
	{
		using CData = t_CData;
		TCVector();
		TCVector(TCVector &&_Other);
		TCVector(TCVector const &_Other);
		~TCVector();
		TCVector &operator = (TCVector &&_Other);
		TCVector &operator = (TCVector const &_Other);
		t_CData &operator [] (int _Index);
		t_CData &f_Insert(t_CData const &_Data);
		t_CData &f_GetFirst();
		void f_Remove(int _Index);
		void f_Clear();
		void f_SetLen(int _Len);
		int f_GetLen() const;
		TCVector &operator += (TCVector const &_Other);
		template <typename tf_FVisit>
		void f_ForEach(tf_FVisit &&_fVisit);
	};
	template <typename t_CType>
	struct TCUniquePointer
	{
		TCUniquePointer &operator = (decltype(nullptr));
		t_CType *operator -> () const;
		t_CType &operator * () const;
		t_CType *f_Get() const;
		void f_Clear();
	};
	bool fg_Cond();
	TCFuture<int> fg_Wait();
	template <typename t_CType>
	void fg_TakeRef(t_CType &_Value);
	template <typename t_CType>
	void fg_TakeConst(t_CType const &_Value);
	template <typename t_CType>
	void fg_Keep(t_CType &&_Value);
	template <typename t_CType>
	t_CType &fg_IdBodiless(t_CType &_Value);
	template <typename t_CType>
	t_CType &fg_IdBody(t_CType &_Value)
	{
		return _Value;
	}
	template <typename t_CType>
	void fg_ClearBody(t_CType &_Value)
	{
		_Value.f_Clear();
	}
	template <typename t_CType>
	struct TCFunctionModel
	{
		template <typename tf_F>
		TCFunctionModel &operator = (tf_F &&_f);
	};
}
using NPh::fg_Move;
using NPh::fg_Swap;

using CMap = NPh::TCMap<int, NPh::CE>;
struct CH { DMibActorEntries(Destroy) CMap m_M; };
struct CA : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CMap mp_Other;
	CH mp_H;
	NPh::TCUniquePointer<CH> mp_pH;
	CA *mp_pOther = nullptr;
	NPh::TCFunctionModel<void ()> mp_fKept;
	CA()
	{
		mp_M.f_Clear(); // C
		mp_H.m_M.f_Clear(); // C
		(void)fg_Move(mp_H).m_M.f_Xor(CMap()); // C
		mp_pH->m_M.f_Clear(); // C [switch R3 section 3]
		mp_fKept = [this] { mp_M.f_Clear(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	void f_Normal()
	{
		mp_M.f_Remove(1); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		this->mp_M.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		auto &rM = mp_M;
		rM = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it is assigned here without the authority of those phases on its own object (names rule N1e)
		auto *pM = &mp_M;
		*pM -= CMap(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'operator-=' here without the authority of those phases on its own object (names rule N1a)
		(NPh::fg_Cond() ? mp_M : mp_Other).f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		mp_Other.f_Clear(); // C
		mp_pOther->mp_M.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		auto Taken = fg_Move(mp_M); // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_M' is declared to lose entries only in Destroy, but it is moved from here without the authority of those phases on its own object (names rule N1e)
		(void)Taken;
		(void)fg_Move(mp_M).f_GetIteratorDestructive(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_GetIteratorDestructive' here without the authority of those phases on its own object (names rule N1a)
		(void)static_cast<CMap &&>(mp_M).f_Xor(CMap()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Xor' here without the authority of those phases on its own object (names rule N1a)
		mp_M.~TCMap(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it is ended here without the authority of those phases on its own object (names rule N1e)
		(void)mp_M.f_FindEqual(1); // C
		(void)mp_M[1]; // C
		(void)mp_M.f_GetLen(); // C
		(void)mp_M.f_Xor(CMap()); // W [impl88 D17: an unclassified non-const function of a listed container; C before] was: C
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Xor' isn't declared to keep entries (DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove them (DMibRemovesEntries); declare it (its body isn't checked against that), list it (EntryGivingMethods, EntryAddingMethods, RemovingMethods), or call it in a function of those phases (names rule N1a)
		auto Copy = mp_M; // C
		(void)Copy;
		auto *pA = &mp_M + 0;
		(void)(*pA).f_GetLen(); // C
		(*pA).f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		decltype(&mp_M) aA[] = {&mp_M}; // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_M' is declared to lose entries only in Destroy, but it is bound here to 'aA', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		(*aA[0]).f_Clear(); // C [switch R2: reported where the rule puts it]
		auto *pB = static_cast<decltype(&mp_M)>(&mp_M);
		(void)(*pB).f_FindEqual(1); // C
		auto *pC = &mp_Other;
		if (NPh::fg_Cond())
			pC = &mp_M;
		pC->f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		[&] { mp_M.f_Clear(); }(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		[&](auto) { mp_M.f_Clear(); }(0); // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
	DMibActorPhase(Destroy) void f_Phase()
	{
		mp_M.f_Clear(); // C
		mp_pH->m_M.f_Clear(); // C
		mp_pOther->mp_M.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		mp_fKept = [this] { mp_M.f_Clear(); }; // C
		[&] { mp_M.f_Clear(); }(); // C
	}
	TCFuture<int> f_Coroutine()
	{
		co_await NPh::fg_Wait();
		mp_M.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		co_return 0;
	}
	static void fs_Static(CA &_This)
	{
		_This.mp_M.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	}
};
void fg_Holder(CH &_H)
{
	_H.m_M.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
}
