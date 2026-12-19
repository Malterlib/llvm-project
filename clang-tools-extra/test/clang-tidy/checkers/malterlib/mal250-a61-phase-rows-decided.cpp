// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 61 item 1: the coordinator's decisions on the phase rows' texts
// and places. (i) A default member initializer that keeps a view of the
// member is reported once, at the initializer's expression in the class,
// whichever constructors run it. (ii) A view or an iterator stored into
// memory is a hand-out reported as given away (the text by the sink: every
// view is followed or given away where it is formed); one returned is a
// change, as a reference returned is. (iii) A generic lambda's body is named
// by the function it is written in. W: reported, C: not.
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
struct CA : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CMap *mp_pAlias = &mp_M; // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'mp_M' is declared to lose entries only in Destroy, but it is stored here into the member 'mp_pAlias', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	CMap::CEntries mp_Kept = mp_M.f_Entries(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into 'mp_Kept', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	NPh::TCFunctionModel<void ()> mp_fKept;
	CA() {}
	CA(int) {}
	CA(char) : mp_pAlias(nullptr), mp_Kept(mp_M.f_Entries()) {} // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into 'mp_Kept', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_Captured()
	{
		auto View = mp_M.f_Entries();
		mp_fKept = [View] { auto Copy = View; Copy.f_GetIterator().f_Remove(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// (Assignment 79, captured classes: the view's copy is followed into the closure's body; the capture at :15 before.)
	}
	void f_CapturedIterator()
	{
		auto It = mp_M.f_GetIterator();
		mp_fKept = [It] { auto Copy = It; Copy.f_Remove(); }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// (Assignment 79, captured classes: the iterator's copy is followed into the closure's body; the capture at :15 before.)
	}
	void f_Stored()
	{
		auto *pView = new CMap::CEntries(mp_M.f_Entries()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into, which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		(void)pView;
	}
	DMibActorPhase(Destroy) void f_StoredInPhase()
	{
		auto *pView = new CMap::CEntries(mp_M.f_Entries()); // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into, which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		(void)pView;
	}
	CMap::CEntries f_Returned()
	{
		return mp_M.f_Entries(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into 'f_Returned', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
	void f_Generic()
	{
		[&](auto)
		{
			mp_M.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		}(0);
	}
	DMibActorPhase(Destroy) void f_GenericInPhase()
	{
		[&](auto)
		{
			mp_M.f_Clear(); // C
		}(0);
	}
};
