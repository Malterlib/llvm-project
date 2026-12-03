// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 34 (the rest), item 2 (CONTRACTS.md §2.3 "Usability on real actors", SOLVER.md §9g): DMibNotGivenBack on
// a parameter p, verified in the function's own body by the new engine: what is returned is derived from nothing in G(p)
// (the places rooted at what p refers to, points to or, by value, is, and every value loaded from them, transitively); a
// call given something in G(p) gives a derived result unless the callee's parameter is declared the same or its result
// can't refer; the root's own objects are each proven by all their writes. Assignment 35 (design (c)): the function also
// stores nothing derived from p where it can be read after the call: a write of something in G(p) into anything but a
// local or temporary whose address is never taken (memory: a member, a global, a static, the heap, a thrown object, a
// local whose address is taken, what a callee can write through a view it is given) is reported where it is made, and
// what is read from memory is then the function's own. There is no old engine for this annotation (OLD: nothing
// reported). `// W`: reported on that line; `// C`: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
namespace NNgb
{
	struct CE { int m_V = 0; };
	struct CHint
	{
		CE *m_pEntry = nullptr;
		CE m_Inline;
		CE *m_pArray[2] = {};
		CHint *m_pNext = nullptr;
		unsigned long m_Address = 0;
		int m_Index = 0;
	};
	struct CDerivedHint : CHint {};
	struct CIt
	{
		CE *m_p = nullptr;
		CIt() = default;
		CIt(CE *_p) : m_p(_p) {}
		CE &operator*() const { return *m_p; }
	};
	struct CKeyWithGet
	{
		CE *m_p = nullptr;
		CE *f_Get() const { return m_p; }
	};
	struct CPair { CE *m_p; int m_i; };
	union UPun { CE *m_p; unsigned long m_n; };
	CE g_E;
	CE *g_pLast = nullptr;
	CHint g_Hint;
	CE *fg_Plain(CHint const &_Hint);
	CE *fg_Declared(DMibNotGivenBack CHint const &_Hint);
	CE *fg_DeclaredPointer(DMibNotGivenBack CHint const *_pHint);
	CE *fg_Two(DMibNotGivenBack CHint const &_A, CHint const &_B);
	int fg_Count(CHint const &_Hint);
	bool fg_Less(CHint const &_L, CHint const &_R);
	CE *fg_ByIndex(int _i);
	CE *fg_PartOf(DMibReturnsPart() CE *_p);
	void fg_Fill(CHint const &_Hint, CE *&o_p);
	template <typename t_CFunction> void fg_Call(t_CFunction &&_fFunction) { _fFunction(); }
	CE *fg_ReadLast();
	struct CBytes { char m_Data[sizeof(CE *)]; };

	struct CMap
	{
		struct CNode { int m_Key = 0; CE m_Value; CNode *m_pNext = nullptr; CNode *m_pLeft = nullptr; CNode *m_pRight = nullptr; };
		CNode *mp_pFirst = nullptr;
		CNode *mp_pRoot = nullptr;
		CE *mp_pCache = nullptr;
		CE mp_Array[4];
		CIt mp_It;
		int mp_Index = 0;

		// The proposal's lookup, a linked list compared with the key: clean.
		CE *f_Find(DMibNotGivenBack int const &_Key)
		{
			for (CNode *pNode = mp_pFirst; pNode; pNode = pNode->m_pNext)
				if (pNode->m_Key == _Key)
					return &pNode->m_Value; // C
			return nullptr; // C
		}

		// Every way a result can be, or reach, the argument (W: reported at the return).
		CE *f_W01(DMibNotGivenBack CE *_p) { return _p; } // W the argument itself
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_W01' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CHint const &f_W02(DMibNotGivenBack CHint const &_Hint) { return _Hint; } // W the argument by reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:68: warning: 'f_W02' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE const *f_W03(DMibNotGivenBack CHint const &_Hint) { return &_Hint.m_Inline; } // W a member
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:65: warning: 'f_W03' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *const *f_W04(DMibNotGivenBack CHint const &_Hint) { return &_Hint.m_pArray[1]; } // W an element
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'f_W04' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CHint const *f_W05(DMibNotGivenBack CDerivedHint const &_D) { return &_D; } // W a base of it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:72: warning: 'f_W05' is declared not to give back what '_D' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE *f_W06(DMibNotGivenBack CHint const &_Hint) { return _Hint.m_pEntry; } // W a value loaded through it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'f_W06' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W07(DMibNotGivenBack CHint const &_Hint) { return _Hint.m_pNext->m_pEntry; } // W through two levels
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'f_W07' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W08(DMibNotGivenBack CHint const *_pHint) { return _pHint->m_pEntry; } // W through what a pointer points to
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:60: warning: 'f_W08' is declared not to give back what '_pHint' is given (DMibNotGivenBack), but what it returns {{.*}}
		CE *f_W09(DMibNotGivenBack CHint const &_Hint) { return fg_Plain(_Hint); } // W a callee not declared so
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'f_W09' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CIt f_W10(DMibNotGivenBack CE *_p) { return CIt(_p); } // W through a constructor
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_W10' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE *f_W11(DMibNotGivenBack CHint const &_Hint) { return [&] { return _Hint.m_pEntry; }(); } // W a lambda called in place
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'f_W11' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W12(DMibNotGivenBack CHint const &_Hint, bool _b) { return _b ? _Hint.m_pEntry : nullptr; } // W a conditional
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:68: warning: 'f_W12' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W13(DMibNotGivenBack CHint const &_Hint, bool _b)
		{
			CE *p = &g_E;
			if (_b)
				p = _Hint.m_pEntry;
			return p; // W a local, one of whose stores is
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: 'f_W13' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		}
		CE *f_W14(DMibNotGivenBack void *_p) { return static_cast<CE *>(_p); } // W a cast
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:49: warning: 'f_W14' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE *f_W15(DMibNotGivenBack CHint *_p) { return reinterpret_cast<CE *>(_p); } // W other bytes
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:50: warning: 'f_W15' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE *f_W16(DMibNotGivenBack CE *_p) { return reinterpret_cast<CE *>(reinterpret_cast<unsigned long>(_p)); } // W an integer round trip
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_W16' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE *f_W17(DMibNotGivenBack CHint const &_Hint) { return reinterpret_cast<CE *>(_Hint.m_Address); } // W an integer it holds
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'f_W17' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W18(DMibNotGivenBack CE *_p) { return fg_PartOf(_p); } // W a DMibReturnsPart call on it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_W18' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE *f_W19(DMibNotGivenBack CHint const &_Hint)
		{
			mp_pCache = _Hint.m_pEntry; // W through the object's memory (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:16: warning: 'f_W19' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but here it may store{{.*}}
			return mp_pCache; // C: reported at the store above
		}
		CE *f_W20(DMibNotGivenBack CHint const &_Hint)
		{
			CE *p = nullptr;
			fg_Fill(_Hint, p); // W an out parameter of a callee given it (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:12: warning: 'f_W20' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but here it may store{{.*}}
			return p; // C: reported at the store above
		}
		CE *f_W21(DMibNotGivenBack CHint _Hint) { return _Hint.m_pEntry; } // W a parameter by value
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:52: warning: 'f_W21' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W22(DMibNotGivenBack CE *_p) { return _p + 1; } // W stepped by a number
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_W22' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		int *f_W23(DMibNotGivenBack CE *_p) { return &_p->m_V; } // W a member of what it points to
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:48: warning: 'f_W23' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE &f_W24(DMibNotGivenBack CE &_r) { return _r; } // W a reference result
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_W24' is declared not to give back what '_r' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CIt f_W26(DMibNotGivenBack CIt _It) { return _It; } // W a handle copied
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:48: warning: 'f_W26' is declared not to give back what '_It' is given (DMibNotGivenBack), but here it may store t{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:48: warning: 'f_W26' is declared not to give back what '_It' is given (DMibNotGivenBack), but what it returns her{{.*}}
		CIt f_W27(DMibNotGivenBack CIt const &_It)
		{
			CIt Copy = _It; // W a local copy of a handle (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'f_W27' is declared not to give back what '_It' is given (DMibNotGivenBack), but here it may store t{{.*}}
			return Copy; // C: reported at the store above
		}
		CE *f_W28(DMibNotGivenBack CIt const &_It) { return &*_It; } // W what a handle designates
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:55: warning: 'f_W28' is declared not to give back what '_It' is given (DMibNotGivenBack), but what it returns her{{.*}}
		CE *f_W29(DMibNotGivenBack CHint const &_Hint)
		{
			for (CHint const *p = &_Hint; p; p = p->m_pNext)
				if (p->m_pEntry)
					return p->m_pEntry; // W a loop through it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:13: warning: 'f_W29' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
			return nullptr; // C
		}
		CE *f_W30(DMibNotGivenBack CHint const &_Hint)
		{
			CHint Copy = _Hint; // W a local struct copied from it (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:17: warning: 'f_W30' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but here it may store{{.*}}
			return Copy.m_pEntry; // C: reported at the store above
		}
		CE *f_W31(DMibNotGivenBack CE *_p)
		{
			try
			{
				throw _p; // W thrown and caught (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: 'f_W31' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			}
			catch (CE *pCaught)
			{
				return pCaught; // C: reported at the store above
			}
			return nullptr; // C
		}
		CE *f_W32(DMibNotGivenBack CE *_p)
		{
			static CE *s_p = nullptr;
			s_p = _p; // W a static local (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:10: warning: 'f_W32' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return s_p; // C: reported at the store above
		}
		CE *f_W33(DMibNotGivenBack CE *_p)
		{
			g_pLast = _p; // W a global (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'f_W33' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return g_pLast; // C: reported at the store above
		}
		CE *f_W34(DMibNotGivenBack CE *_p)
		{
			CE **pp = &_p;
			return *pp; // W the parameter read through its address
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: 'f_W34' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		}
		CE *f_W35(DMibNotGivenBack CKeyWithGet const &_Key) { return _Key.f_Get(); } // W a member function of it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'f_W35' is declared not to give back what '_Key' is given (DMibNotGivenBack), but what it returns he{{.*}}
		CE *f_W36(DMibNotGivenBack CHint const &_Hint) { return fg_Count(_Hint) ? fg_Plain(_Hint) : nullptr; } // W a call in a conditional
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'f_W36' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W37(DMibNotGivenBack CHint const &_Hint)
		{
			auto fGet = [&] { return _Hint.m_pEntry; }; // W a closure capturing it, called later (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:17: warning: 'f_W37' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but here it may store{{.*}}
			return fGet(); // C: reported at the store above
		}
		CE *f_W38(DMibNotGivenBack CHint const &_Hint) { return fg_Two(g_Hint, _Hint); } // W given to a parameter not declared so
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'f_W38' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W39(DMibNotGivenBack CE *_p) { return reinterpret_cast<CE *>(reinterpret_cast<unsigned long>(_p) + 0); } // W an integer computed from it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:47: warning: 'f_W39' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE *f_W40(DMibNotGivenBack CHint const &_Hint) { return &_Hint.m_pEntry[2]; } // W an element of what it holds
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:59: warning: 'f_W40' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W41(DMibNotGivenBack CE *_p)
		{
			CIt It(_p); // W a local handle made from it (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: 'f_W41' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return It.m_p; // C: reported at the store above
		}
		CPair f_W42(DMibNotGivenBack CE *_p) { return {_p, 1}; } // W braces holding it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:49: warning: 'f_W42' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		CE *const &f_W43(DMibNotGivenBack CHint const &_Hint) { return _Hint.m_pEntry; } // W a reference to a slot in it
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'f_W43' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CHint const *f_W44(DMibNotGivenBack CHint const &_Hint) { return __builtin_addressof(_Hint); } // W its address by the builtin
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:68: warning: 'f_W44' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
		CE *f_W45(DMibNotGivenBack CE *_p)
		{
			UPun Pun;
			Pun.m_p = _p; // W a union (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'f_W45' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return Pun.m_p; // C: reported at the store above
		}
		CE *f_W46(DMibNotGivenBack CE *_p)
		{
			CE *q;
			__builtin_memcpy(&q, &_p, sizeof q); // W memcpy (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:25: warning: 'f_W46' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return q; // C: reported at the store above
		}
		CE *f_W47(DMibNotGivenBack CE *_p)
		{
			mp_It = CIt(_p); // W a handle of the object assigned from it (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:16: warning: 'f_W47' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return mp_It.m_p; // C: reported at the store above
		}
		CE *f_W48(DMibNotGivenBack CE *_p, bool _b)
		{
			CE *p = _p;
			CE *q = p;
			return _b ? q : nullptr; // W through two locals
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: 'f_W48' is declared not to give back what '_p' is given (DMibNotGivenBack), but what it returns here{{.*}}
		}

		CE *f_W49(DMibNotGivenBack CE *_p)
		{
			CE *q = &g_E;
			__asm__ volatile("" : "+r"(q) : "r"(_p)); // W inline assembly given it (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:4: warning: 'f_W49' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return q; // C: reported at the store above
		}
		CE *f_W50(DMibNotGivenBack CE *_p)
		{
			CE *q = &g_E;
			fg_Call([&] { q = _p; }); // W a closure given to a callee, capturing it (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:13: warning: 'f_W50' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return q; // C: reported at the store above
		}
		CE *f_W51(DMibNotGivenBack CE *_p)
		{
			g_pLast = _p; // W a callee reading memory the body gave it (a store: reported where it is made)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:14: warning: 'f_W51' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return fg_ReadLast(); // C: reported at the store above
		}
		CE *f_W52(DMibNotGivenBack CHint const &_Hint)
		{
			CE *(*pFind)(CHint const &) = &fg_Declared;
			return pFind(_Hint); // W an indirect call (no declaration is known)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:11: warning: 'f_W52' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but what it returns h{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:17: warning: 'f_W52' is declared not to give back what '_Hint' is given (DMibNotGivenBack), but here it may store{{.*}}
		}

		// Results that only look related (C: clean).
		CE *f_C02(DMibNotGivenBack int const &_Key) { return f_Find(_Key); } // C a lookup in the object keyed by it, declared so
		int f_C03(DMibNotGivenBack CHint const &_Hint) { return fg_Count(_Hint); } // C a count
		CE f_C04(DMibNotGivenBack CE const &_E) { return _E; } // C a copy of plain data
		CE *f_C05(DMibNotGivenBack CHint const &_Hint) { return &mp_Array[_Hint.m_Index]; } // C an element of the object, by an index from it
		CE *f_C06(DMibNotGivenBack CHint const &_Hint) { return fg_Less(_Hint, g_Hint) ? &mp_Array[0] : nullptr; } // C a comparison deciding
		CE *f_C07(DMibNotGivenBack CHint const &_Hint) { return fg_ByIndex(_Hint.m_Index); } // C a callee given a number from it
		CE *f_C08(DMibNotGivenBack CHint const &_Hint) { return fg_Declared(_Hint); } // C a callee declared so
		CIt f_C09(DMibNotGivenBack int const &_Key) { return CIt(f_Find(_Key)); } // C a handle made of what the lookup found
		CE *f_C10(DMibNotGivenBack CE *_p) { return nullptr; } // C null
		CE *f_C11(DMibNotGivenBack CE *_p) { return &g_E; } // C a global
		CE *f_C12(DMibNotGivenBack CE *_p, CE *_q) { return _q; } // C another parameter
		CE *f_C13(DMibNotGivenBack CE *_p)
		{
			CE *p = mp_pCache;
			if (!p)
				p = &mp_Array[0];
			return p; // C a local of the object's
		}
		CE *f_C14(DMibNotGivenBack int const &_Key)
		{
			CE *pFound = nullptr;
			for (CNode *pNode = mp_pFirst; pNode; pNode = pNode->m_pNext)
				if (pNode->m_Key == _Key)
				{
					pFound = &pNode->m_Value;
					break;
				}
			return pFound; // C a loop with a local result
		}
		CE *f_C15(DMibNotGivenBack CE const *_p)
		{
			for (CNode *pNode = mp_pFirst; pNode; pNode = pNode->m_pNext)
				if (&pNode->m_Value == _p)
					return &pNode->m_Value; // C the same object found in the object's own list (derivation, not identity)
			return nullptr; // C
		}
		static int fs_Compare(CNode const *_pNode, DMibNotGivenBack int const &_Key) { return _pNode->m_Key - _Key; }
		CNode *fp_Search(CNode *_pNode, DMibNotGivenBack int const &_Key)
		{
			if (!_pNode)
				return nullptr; // C
			int Compare = fs_Compare(_pNode, _Key);
			if (Compare == 0)
				return _pNode; // C
			return fp_Search(Compare < 0 ? _pNode->m_pRight : _pNode->m_pLeft, _Key); // C a recursive search
		}
		CE *f_C17(DMibNotGivenBack int _Key) { return fg_ByIndex(_Key); } // C a number by value
		bool f_C18(DMibNotGivenBack CE *_p) { return _p == mp_pCache; } // C a truth value
		CE *f_C19(DMibNotGivenBack CHint const &_Hint) { return mp_Array + (_Hint.m_Index & 3); } // C the object's array stepped by a number from it
		CE *f_C20(DMibNotGivenBack CHint const &_Hint)
		{
			mp_Index = _Hint.m_Index;
			return &mp_Array[mp_Index]; // C a number from it kept in the object
		}
		CE *f_C21(DMibNotGivenBack CE *_p) { return [&] { return mp_pCache; }(); } // C a lambda called in place
		CIt f_C22(DMibNotGivenBack CE *_p) { return mp_It; } // C the object's handle copied
		CE *f_C23(DMibNotGivenBack CE *_p)
		{
			mp_pCache = &mp_Array[1];
			return mp_pCache; // C the object's memory, given the object's own
		}
		CE *f_C24(DMibNotGivenBack CHint const *_pHint) { return fg_DeclaredPointer(_pHint); } // C a callee declared so, by pointer
		CE &f_C25(DMibNotGivenBack int const &_Key) { return mp_Array[_Key & 3]; } // C a reference into the object
		CPair f_C26(DMibNotGivenBack CE *_p) { return {mp_pCache, _p ? 1 : 0}; } // C braces of the object's and a number
		CE *f_C27(DMibNotGivenBack CE *_p, CE *_q) { return _p == _q ? _q : nullptr; } // C another parameter, compared with it
		CE *f_C28(DMibNotGivenBack CHint const &_Hint) { return fg_Two(_Hint, g_Hint); } // C given to the parameter declared so
		CE *f_C29(DMibNotGivenBack CE *_p) { return fg_ReadLast(); } // C a callee reading memory the body gave nothing
		CE *f_C31(DMibNotGivenBack CHint const *_pHint) { return fg_ByIndex(_pHint->m_Index); } // C a number read through a pointer key
		CBytes f_C30(DMibNotGivenBack CE *_p)
		{
			CBytes Bytes;
			__builtin_memcpy(Bytes.m_Data, &_p, sizeof _p); // W a store into a local whose address is taken (Assignment 35)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'f_C30' is declared not to give back what '_p' is given (DMibNotGivenBack), but here it may store th{{.*}}
			return Bytes; // C: the result isn't judged (stated limit: a result of bytes isn't a pointer, reference, view, iterator or handle)
		}
	};
}
