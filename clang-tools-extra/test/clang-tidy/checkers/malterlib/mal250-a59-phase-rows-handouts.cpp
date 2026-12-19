// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rows' hand-outs: a
// changeable view of a member declared DMibActorEntries that leaves what the
// solver follows is a change where it leaves: returned by a non-const
// reference (an accessor), stored into a struct (a local one too), converted
// to `void *` or an integer, given to a parameter by a non-const reference or
// pointer (with or without a body), given to a callable or a virtual function
// (given away in any function). A function of its phases may keep one; a
// constructor gives a kept one away. A const view, a copy by a listed
// container, `+ 0` followed: nothing. W: reported, C: not.
#include "malterlib-actor-phase.h"
namespace NPh
{
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &_Value);
	template <typename t_CType>
	t_CType &&fg_Move(t_CType &&_Value);
	template <typename t_CType>
	void fg_Swap(t_CType &_Left, t_CType &_Right);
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
	NPh::TCFunctionModel<void ()> mp_fKept;
	CMap &fp_M()
	{
		return mp_M; // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_M' is declared to lose entries only in Destroy, but it is returned here by 'fp_M', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
	CMap const &fp_ConstM()
	{
		return mp_M; // C
	}
	CA()
	{
		NPh::fg_TakeRef(mp_M); // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeRef', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		NPh::fg_Keep(&mp_M); // W (NY3, Assignment 86: a pointer given by a forwarding reference in a constructor is given away)
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Keep', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		(void)reinterpret_cast<unsigned long>(&mp_M); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_M' is declared to lose entries only in Destroy, but it is converted here to an integer (names rule N1f)
		(void)reinterpret_cast<unsigned long>(&mp_pH->m_M); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_M' is declared to lose entries only in Destroy, but it is converted here to an integer (names rule N1f)
	}
	void f_Normal()
	{
		NPh::fg_TakeRef(mp_M); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeRef', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		NPh::fg_TakeConst(mp_M); // C
		NPh::fg_ClearBody(mp_M); // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_ClearBody', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		NPh::fg_Keep(&mp_M); // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Keep', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		mp_M.f_ForEach([](auto &) {}); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_ForEach' is called on it here, which the lists don't say keeps its entries (names rule N1a)
		mp_M.f_Visit(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_Visit' is called on it here, which the lists don't say keeps its entries (names rule N1a)
		(void)reinterpret_cast<unsigned long>(&mp_M); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'mp_M' is declared to lose entries only in Destroy, but it is converted here to an integer (names rule N1f)
		struct { CMap *m_p; } Kept{&mp_M}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_M' is declared to lose entries only in Destroy, but it is stored here into the member 'm_p', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		(void)Kept;
		void *pV = &mp_M; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'mp_M' is declared to lose entries only in Destroy, but it is converted here (BitCast) (names rule N1f)
		(void)pV;
		mp_Other = mp_M; // C
		auto *pA = &mp_M + 0;
		(void)pA->f_GetLen(); // C
		(void)NPh::fg_IdBodiless(mp_M).f_GetLen(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_IdBodiless', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
	DMibActorPhase(Destroy) void f_Phase()
	{
		NPh::fg_TakeRef(mp_M); // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_TakeRef', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		NPh::fg_Keep(&mp_M); // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it is given here by non-const reference or pointer to 'fg_Keep', whose parameter '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		mp_M.f_ForEach([](auto &) {}); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but 'f_ForEach' is called on it here, which the lists don't say keeps its entries (names rule N1a)
	}
};
