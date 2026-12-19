// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 60 item 2: the phase rows' views and iterators (sink 8). A
// handle of a member declared DMibActorEntries is the object a call makes
// whose list fact on the member is MakesIterator / MakesView, a call on a
// handle whose fact as its kind (view, iterator) makes another, or a copy,
// move or assignment of one; each use is judged by the handle's fact
// (a removing function: a removal from the member), given to a parameter
// (but by a const reference: a hand-out), kept (stored into memory,
// returned, captured by a lambda that leaves) or given away. W: reported,
// C: not.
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
	CMap mp_Other;
	CA *mp_pOther = nullptr;
	NPh::TCFunctionModel<void ()> mp_fKept;
	CMap::CIterator mp_It;
	CA()
	{
		mp_M.f_GetIterator().f_Remove(); // C
		mp_It = mp_M.f_GetIterator(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_M' is declared to lose entries only in Destroy, but it is stored here into 'mp_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
	void f_Normal()
	{
		mp_M.f_GetIterator().f_Remove(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto It = mp_M.f_GetIterator(); ++It; (void)*It; } // C
		{ auto It = mp_M.f_GetIterator(); It.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto It = mp_M.f_GetIterator(); auto It2 = It; It2.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto It = mp_M.f_GetIterator(); CMap::CIterator It2; It2 = It; It2.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto Entries = mp_M.f_Entries(); Entries.f_GetIterator().f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto Entries = mp_M.f_Entries(); auto It = Entries.f_GetIterator(); ++It; } // C
		{ auto Entries = mp_M.f_Entries(); auto Copy = Entries; Copy.f_GetIterator().f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto It = mp_M.f_GetIterator(); NPh::fg_TakeRef(It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		{ auto Entries = mp_M.f_Entries(); NPh::fg_Keep(Entries); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		{ auto It = mp_M.f_GetIterator(); NPh::fg_TakeConst(It); } // W (Assignment 64: given to a function, a hand-out whatever its constness)
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		{ auto It = mp_M.f_GetIterator(); auto &rIt = It; rIt.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto It = mp_M.f_GetIterator(); auto It2 = fg_Move(It); It2.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		{ struct CS { CMap::CIterator m_It; } S{mp_M.f_GetIterator()}; S.m_It.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into 'm_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		{ auto It = mp_M.f_GetIterator(); [&] { It.f_Remove(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto It = mp_M.f_GetIterator(); [It]() mutable { It.f_Remove(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		mp_It = mp_M.f_GetIterator(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_M' is declared to lose entries only in Destroy, but it is stored here into 'mp_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		mp_Other.f_GetIterator().f_Remove(); // C
		mp_pOther->mp_M.f_GetIterator().f_Remove(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto It = mp_M.f_GetIterator(); mp_fKept = [It]() mutable { It.f_Remove(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
// (Assignment 79, captured classes: the iterator's copy is followed into the closure's body, its removal reported there; the
// capture at :49 before.)
		{ auto It = mp_Other.f_GetIterator(); It.f_Remove(); } // C
	}
	DMibActorPhase(Destroy) void f_Phase()
	{
		mp_M.f_GetIterator().f_Remove(); // C
		{ auto It = mp_M.f_GetIterator(); It.f_Remove(); } // C
		{ auto Entries = mp_M.f_Entries(); Entries.f_GetIterator().f_Remove(); } // C
		mp_pOther->mp_M.f_GetIterator().f_Remove(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Remove' here without the authority of those phases on its own object (names rule N1a)
		{ auto It = mp_M.f_GetIterator(); NPh::fg_TakeRef(It); } // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into '_Value', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		mp_It = mp_M.f_GetIterator(); // W [switch R3 section 2]
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: 'mp_M' is declared to lose entries only in Destroy, but it is stored here into 'mp_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		{ auto It = mp_M.f_GetIterator(); mp_fKept = [It]() mutable { It.f_Remove(); }; } // W [switch R3 D3]
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_M' is declared to lose entries only in Destroy, but a local that refers to it is captured here by a closure that can run later; declare the local DMibActorEntries, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
	static CMap::CIterator fs_Ret(CA &_This) { return _This.mp_M.f_GetIterator(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into 'fs_Ret', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	void f_Held()
	{
		struct CWrap { CMap::CIterator m_It; CMap::CIterator *operator->() { return &m_It; } };
		{ CWrap Wrap{mp_M.f_GetIterator()}; Wrap->f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into 'm_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
		{ struct CS { CMap::CIterator m_It; } S{mp_M.f_GetIterator()}; auto S2 = S; S2.m_It.f_Remove(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_M' is declared to lose entries only in Destroy, but it is copied here, an iterator or view of it, into 'm_It', which doesn't declare it DMibActorEntries; declare it, or hand it on explicitly by a function declared DMibDropsAnnotation (fg_Unannotated) (names rule N1d)
	}
};
