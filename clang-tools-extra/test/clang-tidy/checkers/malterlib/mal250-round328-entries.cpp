// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -isystem %S/Inputs/mal250-system

// Round 328, entries-of findings 3 and 4, static-storage findings 2, 6 and 7
// (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
#include "mal250-round328-system.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
inline CEntry g_Foreign;
inline int g_Static = 0;
struct CChanger { void f_Change(CEntry *&_p); };
namespace NR328
{
	template <typename T> struct TCPool { T *f_GetFirst(); };
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		void f_VisitMember(void (CChanger::*_pChange)(T *&), CChanger _Changer);
		void f_VisitMember(void (CChanger::*_pChange)(T *&), CChanger _Changer) const;
		void f_ReplaceAll(int _n, ...);
		void f_ReplaceAll(int _n, ...) const;
		void f_InsertLast(T *_p);
	};
}
struct CState : CPhaseActor
{
	void f_Arguments()
	{
		mp_Free.f_VisitMember(&CChanger::f_Change, CChanger{}); // W (not reported by f96f1eb2df4c) a pointer to member
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_ReplaceAll(1, &g_Foreign); // W (not reported by f96f1eb2df4c) a C-variadic extra
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
		mp_Free.f_ReplaceAll(1, 2); // C a number
	}
	DMibActorEntries(Destroy) NR328::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR328::TCFree<CEntry> mp_Free;
};
// Static 2, a stated limit: a flow through a body in a system header isn't
// verified; the direct form is.
struct CHolder
{
	explicit CHolder(DMibStaticStorage int const *_pStatic);
};
void fg_Make()
{
	int Local = 0;
	CHolder Direct(&Local); // W the direct form
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: '_pStatic' is declared to point to what has static storage{{.*}}
	delete fg_SystemMake<CHolder>(&Local); // C (limit) through a system header
}
// Static 6: a co_return of an annotated pointer reads it.
struct CStatics { DMibStaticStorage int const *m_p = nullptr; };
DMibStaticStorage TCFuture<int const *> fg_CoReturn(CStatics const &_Holder)
{
	co_return _Holder.m_p; // C (reported by f96f1eb2df4c)
}
TCFuture<int> fg_CoReturnValue(CStatics const &_Holder)
{
	co_return *_Holder.m_p; // C
}
// Static 7: through a conversion function declared DMibStaticStorage.
struct CName { DMibStaticStorage operator int const *() const; };
void fg_Need(DMibStaticStorage int const *_p);
void fg_Convert(CName const &_Name)
{
	fg_Need(_Name); // C (reported by f96f1eb2df4c)
	fg_Need(_Name.operator int const *()); // C
}
