// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// The phase rule's last ways a non-const view of a DMibActorEntries collection can come to exist unseen
// (design-entries-3 N3, N5): a data member of the collection named from outside its member functions and not only read
// (its implementation: `mp_List.mp_pFirst = nullptr`); and a view of the representation of an object that holds the
// collection by value (a holder, the actor's `this`), a cast of its address to an unrelated object pointer that isn't
// to const (`void *`, `unsigned char *`, `char *`) or to an integer, reported where formed as a change of each collection
// it holds (where it is given to memset or placement new, reported there as before).

#include "malterlib-actor-phase.h"

using CMap = NMib::NContainer::TCMap<int, int>;
void fg_Opaque(void *);
void fg_Bytes(unsigned char *);
void fg_Int(unsigned long);
struct CState { DMibActorEntries(Destroy) CMap m_Items; int m_Other = 0; };
struct CApp : NMib::NConcurrency::CPhaseActor
{
	DMibActorEntries(Destroy) CMap mp_Map;
	CState mp_State;
	void *mp_pKept = nullptr;
	void f_V1() { fg_Opaque(&mp_State); } // P1 void* holder given
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_Items' has its address converted here to 'void *', throug{{.*}}
	void f_V2() { mp_pKept = &mp_State; } // P2 void* holder kept
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'm_Items' has its address converted here to 'void *', throug{{.*}}
	void f_V3() { reinterpret_cast<unsigned char *>(&mp_State)[0] = 0; } // P3
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_Items' has its address converted here to 'unsigned char *{{.*}}
	void f_V4() { fg_Bytes(reinterpret_cast<unsigned char *>(&mp_State)); } // P4
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_Items' has its address converted here to 'unsigned char *{{.*}}
	void f_V5() { fg_Int(reinterpret_cast<unsigned long>(&mp_State)); } // P5
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
	void f_V6() { fg_Opaque(this); } // P6 actor void*
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'm_Items' has its address converted here to 'void *', throug{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:26: warning: 'mp_Map' has its address converted here to 'void *', through{{.*}}
	void f_V7() { fg_Bytes(reinterpret_cast<unsigned char *>(this)); } // P7
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_Items' has its address converted here to 'unsigned char *{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:59: warning: 'mp_Map' has its address converted here to 'unsigned char *'{{.*}}
	void f_V8() { fg_Int((unsigned long)this); } // P8
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:38: warning: 'mp_Map' has its address converted here to 'unsigned long', {{.*}}
	void f_V9() { fg_Opaque(&mp_Map); } // P9 collection void*
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'mp_Map' has its address converted here to 'void *', through{{.*}}
	void f_V10() { fg_Bytes((unsigned char *)&mp_Map); } // P10
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_Map' has its address converted here to 'unsigned char *'{{.*}}
	void f_V11() { fg_Int((unsigned long)&mp_Map); } // P11
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Map' has its address converted here to 'unsigned long', {{.*}}
	void f_V12() { char *p = (char *)&mp_State; p[0] = 0; } // P12
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Items' has its address converted here to 'char *', throug{{.*}}
	void f_V13() { auto *p = reinterpret_cast<CState *>(reinterpret_cast<unsigned long>(&mp_State)); p->m_Items.f_Clear(); } // P13 round trip
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_Items' has its address converted here to 'unsigned long',{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:99: warning: 'm_Items' is declared to lose entries only in Destroy{{.*}}
	void f_V14() { unsigned char const *p = reinterpret_cast<unsigned char const *>(&mp_State); (void)p; } // C14 const
	void f_V15() { void *p = &mp_State.m_Other; (void)p; } // C15 not a holder
};
struct CList { int *mp_pFirst = nullptr; int mp_Count = 0; struct CInner { int m_N = 0; } mp_Inner; int f_Len() const { return mp_Count; } };
struct CApp2 : NMib::NConcurrency::CPhaseActor
{
	DMibActorEntries(Destroy) CList mp_List;
	void f_N1() { mp_List.mp_pFirst = nullptr; } // N1 W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_List' is declared to lose entries only in Destroy{{.*}}
	void f_N2() { ++mp_List.mp_Count; } // N2 W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
	void f_N3() { int n = mp_List.mp_Count; (void)n; } // N3 C
	void f_N4() { int *p = mp_List.mp_pFirst; (void)p; } // N4 C
	void f_N5() { mp_List.mp_Inner.m_N = 1; } // N5 W
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'mp_List' is declared to lose entries only in Destroy{{.*}}
	void f_N6() { int const &r = mp_List.mp_Count; (void)r; } // N6 C
	void f_N7() { int &r = mp_List.mp_Count; r = 2; } // N7 W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_List' is declared to lose entries only in Destroy, but i{{.*}}
	DMibActorPhase(Destroy) void f_N8() { mp_List.mp_pFirst = nullptr; } // N8 C
};
