// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 330, static-storage finding 1, stable finding 2, entries-of findings
// 1 and 2 and keeps finding 1 in list B (lines marked // W must warn, // C
// must stay clean).
#include "malterlib-actor-phase.h"
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_Link; };
struct CDescription { int m_Value = 0; };
inline CDescription g_Description;
inline CEntry g_Foreign;
DMibStaticStorage CDescription const *g_pStatic = nullptr;
void fg_Need(DMibStaticStorage CDescription const *_p);
DMibStaticStorage CDescription *fg_Static();
// Static 1: a by-copy capture of a local reference is the closure's own.
void fg_Captures()
{
	CDescription &r = g_Description;
	[r] { g_pStatic = &r; fg_Need(&r); }(); // W (not reported by c921b064707b)
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'g_pStatic' is declared to point to what has static storage{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:32: warning: '_p' is declared to point to what has static storage{{.*}}
	[=] { fg_Need(&r); }(); // C not captured: a reference usable in a constant expression names g_Description
	CDescription &rCaptured = *fg_Static();
	[=] { fg_Need(&rCaptured); }(); // W (not reported by c921b064707b) captured by copy
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: '_p' is declared to point to what has static storage{{.*}}
	[&] { fg_Need(&rCaptured); }(); // C by reference, the declaration
}
namespace NR330
{
	template <typename T> struct TCPool { T *f_GetFirst(); };
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		template <typename K> T *f_Find(K const &_Key);
		template <typename K> T *f_Find(K const &_Key) const;
		void f_InsertLast(T *_p);
	};
	template <typename ...tp_CTypes> struct TCVariantLike { alignas(8) unsigned char m_Storage[16]; int m_iType = 0; };
}
struct CTemplateConversion { template <typename T> operator T () const; };
struct CToPointer { operator CEntry * () const; };
struct CNumberKey { operator int () const; };
struct CVisit { void operator ()(CEntry *&_p) const; };
template <typename F> struct TCWrap : F {};
struct CState : CPhaseActor
{
	// Stable 2: an inline-asm operand isn't a discard.
	void f_Asm(int const *_pForeign)
	{
		asm volatile("" : "=r"(mp_Int)); // W (not reported by c921b064707b)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_Int' is declared to change only while its object is made{{.*}}
		asm volatile("" : "=r"(m_pStatic) : "0"(_pForeign)); // W (not reported by c921b064707b)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'm_pStatic' is declared to point to what has static storage{{.*}}
	}
	// Entries 1, 2: the key, by the one walk of what can refer.
	void f_Keys()
	{
		mp_Free.f_InsertLast(mp_Free.f_Find(CNumberKey{})); // C a conversion to a number
		mp_Free.f_InsertLast(mp_Free.f_Find(CTemplateConversion{})); // W (not reported by c921b064707b)
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
		mp_Free.f_InsertLast(mp_Free.f_Find(CToPointer{})); // W (not reported by c921b064707b)
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
		NR330::TCVariantLike<int, CEntry *> Variant;
		mp_Free.f_InsertLast(mp_Free.f_Find(Variant)); // W (not reported by c921b064707b) a pointer as a template argument
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
		mp_Free.f_InsertLast(mp_Free.f_Find(TCWrap<CVisit>{})); // W (not reported by c921b064707b) a call operator through a template-parameter base
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it here may not be one{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool'{{.*}}
	}
	DMibSetInConstructor int mp_Int = 0;
	DMibStaticStorage int const *m_pStatic = nullptr;
	DMibActorEntries(Destroy) NR330::TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR330::TCFree<CEntry> mp_Free;
};
