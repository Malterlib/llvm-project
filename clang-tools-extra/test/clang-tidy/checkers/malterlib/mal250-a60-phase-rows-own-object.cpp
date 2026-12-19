// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.DebugNoNamedOwnObject: true}}" -- -I %S/Inputs

// The own object of the collection rule beyond `this` (D5): a member phase function's `this` and what it holds by
// value or through an owner member, a static or free phase function's actor parameter (D6, judged at the call); a
// pointer member's pointee, also one declared DMibOwnActor or named `m_pThis`, is any object. The second run
// (DebugNoNamedOwnObject) gives the same reports. W: reported, C: not.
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
struct CB : NMib::NConcurrency::CActor
{
	DMibActorEntries(Destroy) CMap mp_M;
	CB *mp_pOther = nullptr;
	struct CImpl
	{
		DMibDelegatedActorImplementation(CB);
		NPh::TCFunctionModel<void ()> m_fKept;
		DMibActorPhase(Destroy) void f_D1() { m_pThis->mp_M.f_Clear(); } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_D2() { auto pThis = m_pThis; pThis->mp_M.f_Clear(); } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_D3() { auto pThis = m_pThis; [pThis] { pThis->mp_M.f_Clear(); }(); } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_D4() { auto pThis = m_pThis; m_fKept = [pThis] { pThis->mp_M.f_Clear(); }; } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_D5() { m_fKept = [this] { m_pThis->mp_M.f_Clear(); }; } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_D6() { m_fKept = [pThis = m_pThis] { pThis->mp_M.f_Clear(); }; } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_D7() { auto &App = *m_pThis; m_fKept = [&App] { App.mp_M.f_Clear(); }; } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) TCFuture<int> f_D8() { auto pThis = m_pThis; co_await NPh::fg_Wait(); pThis->mp_M.f_Clear(); co_return 0; } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_N1() { m_pThis->mp_M.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		void f_N2() { auto pThis = m_pThis; m_fKept = [pThis] { pThis->mp_M.f_Clear(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_W1() { m_pThis->mp_pOther->mp_M.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_W2() { auto pThis = m_pThis->mp_pOther; m_fKept = [pThis] { pThis->mp_M.f_Clear(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		DMibActorPhase(Destroy) void f_W3() { auto pThis = m_pThis; pThis = pThis->mp_pOther; pThis->mp_M.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
		CImpl() { m_pThis->mp_M.f_Clear(); } // W (outside the phases)
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	};
	DMibActorPhase(Destroy) static void fs_D1(CB *_pApp) { _pApp->mp_M.f_Clear(); } // C
	DMibActorPhase(Destroy) static void fs_D2(CB &_App) { _App.mp_M.f_Clear(); } // C
	DMibActorPhase(Destroy) static void fs_D3(CB *_pApp) { NPh::TCFunctionModel<void ()> fKept; fKept = [_pApp] { _pApp->mp_M.f_Clear(); }; } // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	static void fs_W1(CB *_pApp) { _pApp->mp_M.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
	DMibActorPhase(Destroy) static void fs_W2(CB *_pApp) { _pApp = _pApp->mp_pOther; _pApp->mp_M.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
};
struct COwnHelper { DMibOwnActor CB *m_pApp; DMibActorPhase(Destroy) void f_D() { m_pApp->mp_M.f_Clear(); } }; // W [switch R3 D5]
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
struct CNamedHelper { CB *m_pThis; DMibActorPhase(Destroy) void f_D() { m_pThis->mp_M.f_Clear(); } }; // W: a pointer member's pointee is any object (D5)
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
struct COtherHelper { CB *m_pApp; DMibActorPhase(Destroy) void f_D() { m_pApp->mp_M.f_Clear(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a)
struct CDeclaredParameter { DMibActorPhase(Destroy) void f_D(DMibOwnActor CB *_pApp); };
void CDeclaredParameter::f_D(CB *_pApp) { _pApp->mp_M.f_Clear(); } // C
DMibActorPhase(Destroy) void fg_Named(CB *_pThis) { _pThis->mp_M.f_Clear(); } // C
DMibActorPhase(Destroy) void fg_Actor(CB *_pApp) { _pApp->mp_M.f_Clear(); } // C
