// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.NewEngineRules: 'DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;DMibReturnsThreadLocal;DMibSetInConstructor'}}" -- -I %S/Inputs

// Fix list 14 item 4 (reviews/audit-sixth-2 A-F2): a data member of a handle followed in a local or a temporary is no
// operation of the handle's own: what it gives leaves, as the old engine has it; the handle's own operations stay
// trusted.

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
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_Kept() { auto It = m_SV.begin(); g_pValF = It.m_pCur; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_Temp() { m_SV.begin().m_pCur->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_Address() { auto It = m_SV.begin(); CVal **pp = &It.m_pCur; (*pp)->m_X = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	CActorG() { auto It = m_SV.begin(); g_pValF = It.m_pCur; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_SV' is declared to change only while its object is made ({{.*}}
	void f_Read() { auto It = m_SV.begin(); g_pValF = nullptr; (void)(*It).m_X; } // C: the handle's own operation, read
};
