// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Fix list 16 (reviews/audit-sixth-2 A-F2, reviews/audit-sixth-3 B-F1): a handle is followed in a local or a temporary
// only while EVERY use of it, and of every value that designates it (a reference alias, its address, a base subobject),
// is on the closed list of its trusted operations (`*`, `->`, `[]`, steps, comparisons, a copy or move into another
// such handle object, its end; a const member function or a conversion with no parameter, by what it gives). Anything
// else (a data member, `.*`, a bit cast) leaves the handle unfollowed: its making from the member by a non-const
// accessor is reported, as before handles were followed.

#include "malterlib-actor-phase.h"
using namespace NMib::NContainer;
namespace NMib::NContainer
{
	template <typename t_CValue>
	struct TCSet
	{
		struct CIteratorConst
		{
			t_CValue const &operator * () const;
			t_CValue const *operator -> () const;
			CIteratorConst &operator ++ ();
			bool operator == (CIteratorConst const &) const;
		};
		struct CIterator
		{
			t_CValue &operator * () const;
			t_CValue *operator -> () const;
			CIterator &operator ++ ();
			CIterator operator ++ (int);
			CIterator &operator += (int);
			bool operator == (CIterator const &) const;
			operator CIteratorConst () const;
			explicit operator bool () const;
			CIterator f_GetIterator() const;
			t_CValue *f_GetCurrent() const;
			operator t_CValue * () const;
			void f_Next();
			void f_Remove();
			t_CValue &operator [] (int) const;
			CIterator operator + (int) const;
			t_CValue *m_pCur;
			CIterator const &f_Self() const;
		};
		CIterator f_GetIterator();
		CIteratorConst f_GetIterator() const;
		CIterator f_Find(int const &_Key);
		CIteratorConst f_Find(int const &_Key) const;
		CIterator begin();
		CIterator end();
		CIteratorConst begin() const;
		CIteratorConst end() const;
	};
}
struct CVal
{
	int m_X;
};
inline int g_I;
inline bool g_B;
using CSetIt = TCSet<int>::CIterator;
using CSetItC = TCSet<int>::CIteratorConst;
using CSetVIt = TCSet<CVal>::CIterator;
inline CSetIt g_SIt;
inline CSetIt *g_pSIt;
inline CVal *g_pVal;
inline int *g_pI;
void fg_SByValue(CSetIt);
void fg_SByRef(CSetIt &);
template <typename T> void fg_Swap(T &, T &);
template <typename F> void fg_Later(F _f);
bool fg_Cond();
struct CHolderIt { CSetIt m_It; };
inline CHolderIt g_HolderIt;
struct CWrapIt { CSetIt m_It; CWrapIt(CSetIt _It) : m_It(_It) {} };
inline CWrapIt g_W{CSetIt{}};
inline CVal *g_pValF;
struct CActorG : CActor
{
	DMibSetInConstructor TCSet<CVal> m_SV;
	void f_Local() { auto It = m_SV.begin(); It.m_pCur->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_Kept() { auto It = m_SV.begin(); g_pValF = It.m_pCur; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_Temp() { m_SV.begin().m_pCur->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_Address() { auto It = m_SV.begin(); CVal **pp = &It.m_pCur; (*pp)->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	CActorG() { auto It = m_SV.begin(); g_pValF = It.m_pCur; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_Read() { auto It = m_SV.begin(); g_pValF = nullptr; (void)(*It).m_X; } // C: the handle's own operation, read
};
template <typename To, typename From> To fg_BitCast(From const &_From) { return __builtin_bit_cast(To, _From); }
struct CActorF : CActor
{
	DMibSetInConstructor TCSet<CVal> m_SV;
	void f_PmWrite() { auto It = m_SV.begin(); (It.*(&CSetVIt::m_pCur))->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_PmKept() { auto It = m_SV.begin(); g_pValF = It.*(&CSetVIt::m_pCur); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_PmTemp() { (m_SV.begin().*(&CSetVIt::m_pCur))->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_BitCastKept() { auto It = m_SV.begin(); g_pValF = __builtin_bit_cast(CVal *, It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_BitCastTemp() { g_pValF = __builtin_bit_cast(CVal *, m_SV.begin()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_AliasFieldKept() { auto It = m_SV.begin(); auto &R = It; g_pValF = R.m_pCur; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_AliasFieldWrite() { auto It = m_SV.begin(); auto &R = It; R.m_pCur->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_ConstAliasField() { auto It = m_SV.begin(); auto const &R = It; g_pValF = R.m_pCur; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_HelperBitCast() { auto It = m_SV.begin(); g_pValF = fg_BitCast<CVal *>(It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_SelfField() { auto It = m_SV.begin(); It.f_Self().m_pCur->m_X = 1; } // W (both engines were silent)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_BindingRef() { auto It = m_SV.begin(); auto &[rp] = It; rp->m_X = 1; } // W (both engines were silent)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	CActorF(int) { auto It = m_SV.begin(); g_pValF = It.*(&CSetVIt::m_pCur); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	CActorF(char) { auto It = m_SV.begin(); g_pValF = __builtin_bit_cast(CVal *, It); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	CActorF(short) { auto It = m_SV.begin(); auto &R = It; g_pValF = R.m_pCur; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_PmRead() { auto It = m_SV.begin(); g_I = (It.*(&CSetVIt::m_pCur))->m_X; } // C (the old engine reports it too)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_AliasRead() { auto It = m_SV.begin(); auto &R = It; g_I = R.m_pCur->m_X; } // C (the old engine reports it too)
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	// The trusted operations, through a reference alias, a copy, a step and a comparison: followed.
	void f_AliasArrowRead() { auto It = m_SV.begin(); auto &R = It; g_I = R->m_X; } // C
	void f_AliasArrowWrite() { auto It = m_SV.begin(); auto &R = It; R->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_CopyStepRead() { auto It = m_SV.begin(); auto J = It; ++J; g_B = J == m_SV.end(); g_I = (*J).m_X; } // C
	void f_CopyStepWrite() { auto It = m_SV.begin(); auto J = It; ++J; (*J).m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_PostStepRead() { auto It = m_SV.begin(); g_I = (*It++).m_X; } // C
	void f_PlusRead() { auto It = m_SV.begin(); g_I = (It + 1)->m_X; } // C
	void f_EndLoopRead() { for (auto It = m_SV.begin(); !(It == m_SV.end()); ++It) g_I += It->m_X; } // C
	// A const member function or a conversion with no parameter, by what it gives.
	void f_BoolLoopRead() { for (auto It = m_SV.f_GetIterator(); It; ++It) g_I += It->m_X; } // C
	void f_BoolLoopWrite() { for (auto It = m_SV.f_GetIterator(); It; ++It) It->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_CurrentRead() { auto It = m_SV.begin(); g_I = It.f_GetCurrent()->m_X; } // C
	void f_CurrentWrite() { auto It = m_SV.begin(); It.f_GetCurrent()->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_ConvertKept() { auto It = m_SV.begin(); g_pValF = It; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_SelfDerefWrite() { auto It = m_SV.begin(); (*It.f_Self()).m_X = 1; } // W (the old engine is silent)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_SelfArrowRead() { auto It = m_SV.begin(); g_I = It.f_Self()->m_X; } // C
};
