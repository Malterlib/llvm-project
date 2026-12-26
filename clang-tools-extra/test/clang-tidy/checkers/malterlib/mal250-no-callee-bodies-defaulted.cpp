// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=S %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -DSEEN -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=D %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Operators defaulted outside their class and views in a template argument (R355), with the bodies in sight (S) and only declared (D):
// the same at the call; what is defaulted later is reported in its own body. W: a defect, C: right, "?": judged as it can't be told.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
#ifdef SEEN
#define B(...) __VA_ARGS__
#else
#define B(...) ;
#endif
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
struct CD { int m_V = 0; }; DMibStaticStorage inline CD *g_pSlot = nullptr; inline CD g_D;
struct D01 { DMibSetInConstructor int m_V = 0; D01(); D01(D01 const &); D01 &operator = (D01 const &); };
void f01(D01 &a, D01 const &b) { a = b; } // C the call
#ifdef SEEN
D01 &D01::operator = (D01 const &) = default; // W its own body
// CHECK-MESSAGES-S: :[[@LINE-1]]:34: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'operator=', or given where it can b{{.*}}
#endif
struct D02 { DMibSetInConstructor int m_V = 0; D02(); D02(D02 const &); D02 &operator = (D02 const &) = default; };
void f02(D02 &a, D02 const &b) { a = b; } // W defaulted in the class
// CHECK-MESSAGES-S: :[[@LINE-1]]:34: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f02', where what holds it is replac{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:34: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f02', where what holds it is replac{{.*}}
struct D03 { DMibSetInConstructor int m_V = 0; D03(); D03(D03 const &); D03 &operator = (D03 &&); };
void f03(D03 &a, D03 &b) { a = static_cast<D03 &&>(b); } // C a move
#ifdef SEEN
D03 &D03::operator = (D03 &&) = default; // W its own body
// CHECK-MESSAGES-S: :[[@LINE-1]]:29: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'operator=', or given where it can b{{.*}}
#endif
struct D04 { D01 m_i; }; void f04(D04 &a, D04 const &b) { a = b; } // ? an implicit one over it
struct D05 { D02 m_i; }; void f05(D05 &a, D05 const &b) { a = b; } // W an implicit one over a defaulted
// CHECK-MESSAGES-S: :[[@LINE-1]]:59: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f05', where what holds it is replac{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:59: warning: 'm_V' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'f05', where what holds it is replac{{.*}}
struct D06 : D01 { int m_n; }; void f06(D06 &a, D06 const &b) { a = b; } // ? a derived class
struct D07 { DMibActorPhaseFlag(Destroy) bool m_bGone = false; D07(); D07(D07 const &); D07 &operator = (D07 const &); }; struct D07a : CDistributedAppActor { D07 m_S;
	void f(D07 const &o) { m_S = o; } }; // W? a flag held
// CHECK-MESSAGES-S: :[[@LINE-1]]:25: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:25: warning: assigning the object overwrites 'm_bGone', the flag of a phase, which is only ever set to true, so that what runs in the phase can rely on it{{.*}}
#ifdef SEEN
D07 &D07::operator = (D07 const &) = default; // C the call is what is reported of a flag
#endif
struct D08 { DMibStaticStorage CD *m_p = nullptr; D08(); D08(D08 const &); D08 &operator = (D08 const &); };
void f08(D08 &a, D08 const &b) { a = b; } // C a static storage slot
#ifdef SEEN
D08 &D08::operator = (D08 const &) = default; // ? its own body
#endif
struct D09 { DMibActorEntries(Destroy) TCMap<int, int> m_M; D09(); D09(D09 &&); D09 &operator = (D09 &&); }; struct D09a : CPhaseActor { D09 m_S;
	void f(D09 &o) { m_S = static_cast<D09 &&>(o); } }; // ? a collection moved
#ifdef SEEN
D09 &D09::operator = (D09 &&) = default; // ? its own body
D09::D09(D09 &&) = default; // ? its own body
#endif
struct D10 { DMibSetInConstructor int m_V = 0; D10(); D10(D10 &&); D10 &operator = (D10 &&) = delete; };
D10 f10(D10 &a) { return D10(static_cast<D10 &&>(a)); } // C a move made of an int
#ifdef SEEN
D10::D10(D10 &&) = default; // C a constructor
#endif
struct D11 { DMibSetInConstructor TCMap<int, int> m_M; D11(); D11(D11 &&); };
void f11(D11 &a) { D11 b(static_cast<D11 &&>(a)); } // ? the source of a move is changed
#ifdef SEEN
D11::D11(D11 &&) = default; // ? its own body: it changes the other's
// CHECK-MESSAGES-S: :[[@LINE-1]]:6: warning: 'm_M' is declared to change only while its object is made (DMibSetInConstructor), but is changed here in 'D11', or given where it can be; cha{{.*}}
#endif
template <CD **t_p> void fg_Load() B({ (void)*t_p; }) template <CD **t_p> void fg_Store() B({ static CD L; *t_p = &L; }) template <CD *const *t_p> void fg_LoadC() B({ (void)*t_p; })
void g01() { fg_Load<&g_pSlot>(); } // C? only loads
// CHECK-MESSAGES-S: :[[@LINE-1]]:22: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:22: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
void g02() { fg_Store<&g_pSlot>(); } // ? stores
// CHECK-MESSAGES-S: :[[@LINE-1]]:23: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:23: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
void g03() { fg_LoadC<&g_pSlot>(); } // C declared const
template <CD **t_p> struct TCs { static void fs_Load() B({ (void)*t_p; }) void f_Load() B({ (void)*t_p; }) template <int n> void f_T() B({ (void)*t_p; }) };
void g04() { TCs<&g_pSlot>::fs_Load(); } // C? a static function of a class
// CHECK-MESSAGES-S: :[[@LINE-1]]:14: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:14: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
void g05() { TCs<&g_pSlot> s; s.f_Load(); } // C? a member function
// CHECK-MESSAGES-S: :[[@LINE-1]]:31: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:31: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
void g06() { TCs<&g_pSlot> s; s.f_T<1>(); } // C? a member template
// CHECK-MESSAGES-S: :[[@LINE-1]]:31: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:31: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
void g07() { auto p = &fg_Load<&g_pSlot>; (void)p; } // C? its address
// CHECK-MESSAGES-S: :[[@LINE-1]]:32: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:32: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
template <auto t_p> CD *fg_Auto() B({ return *t_p; }) void g08() { (void)fg_Auto<&g_pSlot>(); } // C? auto
// CHECK-MESSAGES-S: :[[@LINE-1]]:82: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:82: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
template <CD **t_p> struct TCd { TCd() B({ (void)*t_p; }) ~TCd() B({ (void)*t_p; }) }; void g09() { TCd<&g_pSlot> d; } // C? a constructor and a destructor
// CHECK-MESSAGES-S: :[[@LINE-1]]:115: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
// CHECK-MESSAGES-D: :[[@LINE-2]]:115: warning: 'g_pSlot' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to {{.*}}
