// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Assignment 61 item 2: the phase rows' holders (sinks 3 to 6). A holder of
// a member declared DMibActorEntries (a struct holding it by value at any
// depth, or what an owning pointer of OwnerTypes owns) replaced, ended,
// moved out, swapped or exchanged, or a view of its representation formed,
// removes from each member it holds, judged as a removal of the member is
// (allowed in the constructor or destructor of what holds it by value and in
// a function of the member's phases on the own object). A container of
// holders is judged at the user's call by its list effect (a removal or an
// ending of it: a removal from each element's member; moving its elements:
// none); of one no list names, a function that isn't const and gives no
// reference gives the holders away. Code instantiated with the holder's type
// (a container's, a helper template's) isn't judged: nothing is reported in
// it. W: reported, C: not.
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
	struct DMibEntryContainer(t_CData) TCVector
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
		DMibRemovesEntries void f_Remove(int _Index);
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
namespace NQ5
{
	// Containers with bodies that end, move and replace their elements.
	template <typename t_CData>
	void fg_DestroyAll(t_CData *_pData, int _Len)
	{
		for (int i = 0; i < _Len; ++i)
			_pData[i].~t_CData(); // W [switch R3 section 6 / D7]
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own object (names rule N2)
	}
	template <typename t_CData>
	void fg_SwapIt(t_CData &_Left, t_CData &_Right)
	{
		t_CData Temp = fg_Move(_Left);
		_Left = fg_Move(_Right);
		_Right = fg_Move(Temp);
	}
	template <typename t_CData>
	struct TCVector
	{
		t_CData *m_pData = nullptr;
		int m_Len = 0;
		~TCVector() { fg_DestroyAll(m_pData, m_Len); }
		void f_Clear() { fg_DestroyAll(m_pData, m_Len); m_Len = 0; }
		void f_Remove(int _Index) { fg_SwapIt(m_pData[_Index], m_pData[m_Len - 1]); m_pData[--m_Len].~t_CData(); }
		void f_Insert(t_CData &&_Data) { m_pData[m_Len++] = fg_Move(_Data); }
		t_CData &operator [] (int _Index) { return m_pData[_Index]; }
	};
	template <typename t_CData>
	struct TCBag
	{
		t_CData *m_pData = nullptr;
		void f_Clear() { m_pData->~t_CData(); }
		t_CData &f_Get() { return *m_pData; }
		int f_GetLen() const { return 0; }
	};
}
struct CH
{
	DMibActorEntries(Destroy) CMap m_M;
};
struct CHH
{
	CH m_Inner;
	int m_X = 0;
};
struct CA : NMib::NConcurrency::CActor
{
	CH mp_H;
	CHH mp_HH;
	CH mp_Array[2];
	NPh::TCUniquePointer<CH> mp_pH;
	CA *mp_pOther = nullptr;
	NPh::TCVector<CH> mp_HV;
	NPh::TCMap<int, CH> mp_HM;
	NQ5::TCVector<CH> mp_QV;
	NQ5::TCBag<CH> mp_QB;
	CA()
	{
		mp_H = {}; // C
		mp_pH = nullptr; // C
		mp_HV.f_Clear(); // C
	}
	~CA()
	{
		mp_H.~CH(); // C
		mp_pH.f_Clear(); // C
	}
	DMibActorPhase(Destroy) void f_Phase()
	{
		mp_H = {}; // C
		mp_pH.f_Clear(); // C
		mp_HV.f_Clear(); // C
		mp_QV.f_Clear(); // C
	}
	void f_Normal()
	{
		mp_H = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		{ auto Taken = fg_Move(mp_H); (void)Taken; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is moved out here without the authority of those phases on its own object (names rule N2)
		{ CH Other; fg_Swap(mp_H, Other); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is swapped here without the authority of those phases on its own object (names rule N2)
		mp_H.~CH(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own object (names rule N2)
		{ auto Copy = mp_H; (void)Copy; } // C
		(void)reinterpret_cast<char *>(&mp_H); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
		NPh::fg_TakeRef(mp_H); // C (generic code without a body: a change at the call, decided Assignment 68 item 2) [switch R1: a holder handed on keeps its annotation]
		mp_HH = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		mp_HH.m_Inner = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		mp_HH.m_X = 1; // C
		mp_Array[1] = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		mp_pH = nullptr; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
		mp_pH.f_Clear(); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is ended by its owner's reset here without the authority of those phases on its own object (names rule N2)
		*mp_pH = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		(void)mp_pH->m_M.f_GetLen(); // C
		(void)mp_pH.f_Get(); // C
		mp_pOther->mp_H = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		{ CH Local; Local = {}; CH Moved = fg_Move(Local); (void)Moved; } // C
		fp_H() = {}; // W (through an accessor)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		{ auto pMember = &CA::mp_H; (this->*pMember) = {}; } // W (where the pointer to the holder member is formed)
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		(void)reinterpret_cast<unsigned long>(&mp_H + 0); // W
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2)
	}
	CH &fp_H() { return mp_H; } // C (a holder's reference returned is a hand-out, as the collection's: Assignment 67 A2) [switch R1: a holder handed on keeps its annotation]
	void f_Containers()
	{
		mp_HV.f_Clear(); // W: a removing name of the container made with the holder [impl88 LB2; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
		mp_HV.f_Remove(0); // W: the container's declared removal [impl82 R3 (b)2]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
		mp_HV = {}; // W: a container of holders assigned: its operator is the container's code, judged at the call [impl88 LB2; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
		(void)mp_HV.f_Insert(CH{}); // C (relocates the holders)
		mp_HV += NPh::TCVector<CH>(); // C (relocates the holders)
		mp_HV.f_SetLen(4); // W (a removing name: it can shrink) [impl88 LB2; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
		(void)mp_HV.f_GetLen(); // C
		mp_HM.f_Remove(1); // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
		(void)mp_HM[1]; // C
		mp_QV.f_Clear(); // W [impl88 LB2; C before]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is removed from a container, which ends it, here without the authority of those phases on its own object (names rule N2)
		mp_QV.f_Insert(CH{}); // C
		mp_QB.f_Clear(); // W [impl88 D18: declared by its name or declaration, judged at the call; C before] was: C [switch R2: reported where the rule puts it]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is replaced by its own 'f_Clear' here without the authority of those phases on its own object (names rule N2)
		(void)mp_QB.f_Get(); // C
		(void)mp_QB.f_GetLen(); // C
		{ NQ5::TCVector<CH> Local; Local.f_Clear(); } // C
	}
};
// The holder's own function, and a helper with a body given one.
void fg_ResetGiven(CH &_H)
{
	_H = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
}
struct CSelf
{
	DMibActorEntries(Destroy) CMap m_M;
	void f_Reset()
	{
		*this = {}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_M' is declared to lose entries only in Destroy, but what holds it is assigned here without the authority of those phases on its own object (names rule N2)
	}
};
