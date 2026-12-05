// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs

// Assignment 43 item 6 (LOWERING.md "Side branch: generic lambdas in place"): a generic lambda called where it is
// written is lowered in place, its body the specialization the call names, as a lambda that isn't generic is; the
// old engine treats it as a closure that leaves (its by-reference captures let go where it is made), which reports
// the correct forms too. `// W` reported, `// C` clean; `// LIMIT` a form that stays a closure that leaves (an explicit
// object parameter, a generic lambda held in a local and called twice), reported as before.
#include "malterlib-actor-phase.h"
#include "malterlib-not-given-back.h"
using namespace NMib::NConcurrency;
using namespace NMib::NContainer;
template <class T> concept CAny = true;

// DMibStaticStorage.
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
void fg_Need(DMibStaticStorage TV _p);
void s01() { TV v = &gc_C; [&](auto) { fg_Need(v); }(0); } // C by reference
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:48: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s02() { char L = 0; TV v = &L; [&](auto) { fg_Need(v); }(0); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s03() { TV v = &gc_C; [=](auto) { fg_Need(v); }(0); } // C by copy
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:48: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s04() { TV v = &gc_C; fg_Need([&](auto) { return v; }(0)); } // C returned
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:36: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s05() { char L = 0; TV v = &L; fg_Need([&](auto) { return v; }(0)); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:45: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:45: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s06() { TV v = &gc_C; [&](auto v) { fg_Need(v); }(v); } // C the argument's type
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:50: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s07() { TV v = &gc_C; [&](auto... a) { fg_Need(v); }(0, 1); } // C a pack
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s08() { TV v = &gc_C; [&](CAny auto) { fg_Need(v); }(0); } // C a constrained parameter
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s09() { TV v = &gc_C; [&]<class T>(T) { fg_Need(v); }(0); } // C a template parameter list
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s10() { TV v = &gc_C; [&]<class T>() { fg_Need(v); }.template operator()<int>(); } // C explicit template arguments
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:53: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s11() { TV v = &gc_C; [&] { [&](auto) { fg_Need(v); }(0); }(); } // C nested in a lambda called in place
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:54: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s12() { TV v = &gc_C; [&](auto) { [&](auto) { fg_Need(v); }(0); }(0); } // C in another generic one
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:60: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s13() { TV v = &gc_C; for (int i = 0; i < 2; ++i) [&](auto) { fg_Need(v); }(i); } // C in a loop
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:76: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s14() { TV v = nullptr; [&](auto) { v = &gc_C; }(0); fg_Need(v); } // C stored inside
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s15() { char L = 0; TV v = nullptr; [&](auto) { v = &L; }(0); fg_Need(v); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:76: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:76: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s16() { char L = 0; [&](auto) { g_p = &L; }(0); } // W the annotated variable written inside
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:44: warning: 'g_p' is declared to point to what has static storage durati{{.*}}
void s17() { TV v = &gc_C; [&](auto) -> decltype(auto) { return (v); }(0) = &gc_C; fg_Need(v); } // C a reference result
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:92: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s18() { char L = 0; TV v = &gc_C; [&](auto) -> decltype(auto) { return (v); }(0) = &L; fg_Need(v); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:101: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:101: warning: '_p' is declared to point to what has static storage duratio{{.*}}
TCFuture<int> fg_Work();
TCFuture<int> s19() { TV v = &gc_C; co_await fg_Work(); [&](auto) { fg_Need(v); }(0); co_return 0; } // C in a coroutine
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:77: warning: '_p' is declared to point to what has static storage duratio{{.*}}
template <class T> void s20() { TV v = &gc_C; [&](auto) { fg_Need(v); }(T()); } // C in a function template's instantiation
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duratio{{.*}}
template void s20<int>();
struct CS21 { DMibStaticStorage TV m_q = nullptr; CS21() : m_q([&](auto) { return g_p; }(0)) {} }; // C a member initializer
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:64: warning: 'm_q' is declared to point to what has static storage durati{{.*}}
struct CS22 { DMibStaticStorage TV m_q = [](auto x) { return x; }(&gc_C); CS22() {} }; // C a default member initializer
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:42: warning: 'm_q' is declared to point to what has static storage durati{{.*}}
struct CS23 { char m_c = 0; DMibStaticStorage TV m_q = [this](auto) { return &m_c; }(0); CS23() {} }; // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'm_q' is declared to point to what has static storage durati{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'm_q' is declared to point to what has static storage durati{{.*}}
void s24() { TV v = &gc_C; [&](this auto const &) { fg_Need(v); }(); } // LIMIT an explicit object parameter
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:61: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s25() { TV v = &gc_C; auto l = [&](auto) { fg_Need(v); }; l(0); l(0.5); } // LIMIT held, two specializations
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: '_p' is declared to point to what has static storage duratio{{.*}}
void s26() { TV v = &gc_C; (void)[&](auto) -> TCFuture<int> { fg_Need(v); co_return 0; }(0); } // LIMIT a coroutine
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:71: warning: '_p' is declared to point to what has static storage duratio{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:71: warning: '_p' is declared to point to what has static storage duratio{{.*}}

// DMibActorEntriesOf.
struct CEntry { int m_V = 0; };
inline CEntry g_Foreign;
struct CA : CPhaseActor
{
	CA() { CEntry *v = mp_Pool.f_GetFirst(); [&](auto) { m_pCurrent = v; }(0); } // C in a constructor
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:68: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	CA(int) : m_pOther([&](auto) { return mp_Pool.f_GetFirst(); }(0)) {} // C a member initializer
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:21: warning: 'm_pOther' is declared to point to an entry of 'mp_Pool' (DM{{.*}}
	void e01() { CEntry *v = mp_Pool.f_GetFirst(); [&](auto) { m_pCurrent = v; }(0); } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:74: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	void e02() { CEntry *v = &g_Foreign; [&](auto) { m_pCurrent = v; }(0); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	void e03() { CEntry *v = mp_Pool.f_GetFirst(); m_pCurrent = [&](auto) { return v; }(0); } // C returned
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:62: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	void e04() { m_pCurrent = [&](auto) { return &g_Foreign; }(0); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:28: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	void e05() { CEntry *v = nullptr; [&](auto) { v = mp_Pool.f_GetFirst(); }(0); m_pCurrent = v; } // C stored inside
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:93: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	void e06() { CEntry *v = mp_Pool.f_GetFirst(); [&](auto) { mp_Pool.f_Clear(); }(0); m_pCurrent = v; } // W removed inside
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:61: warning: 'mp_Pool' is declared to lose entries only in Destroy, but i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:61: warning: 'mp_Pool' is declared to lose entries only in Destroy, but i{{.*}}
	void e07() { [this](auto) { m_pCurrent = mp_Pool.f_GetFirst(); }(0); } // C this
	TCFuture<int> e08() { CEntry *v = mp_Pool.f_GetFirst(); [&](auto) { m_pCurrent = v; }(0); co_return 0; } // C in a coroutine
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:83: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	void e09() { CEntry *v = mp_Pool.f_GetFirst(); [&](this auto const &) { m_pCurrent = v; }(); } // LIMIT
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:87: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:87: warning: 'm_pCurrent' is declared to point to an entry of 'mp_Pool' ({{.*}}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pCurrent = nullptr;
	DMibActorEntriesOf(mp_Pool) CEntry *m_pOther = nullptr;
};

// DMibReturnsPart.
inline int g_Shared = 0;
struct CPart { int m_Value = 0; int m_Other = 0; };
int *p01(DMibReturnsPart() CPart &_Part) { int *v = &_Part.m_Value; int *r = nullptr; [&](auto) { r = v; }(0); return r; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:119: warning: 'p01' is declared to return a part of what it is given (DMib{{.*}}
int *p02(DMibReturnsPart() CPart &_Part) { int *v = &g_Shared; int *r = nullptr; [&](auto) { r = v; }(0); return r; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:114: warning: 'p02' is declared to return a part of what it is given (DMib{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:114: warning: 'p02' is declared to return a part of what it is given (DMib{{.*}}
int *p03(DMibReturnsPart() CPart &_Part) { int *v = &_Part.m_Value; int *r = nullptr; [&](auto... a) { r = v; }(0, 1); return r; } // C
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:127: warning: 'p03' is declared to return a part of what it is given (DMib{{.*}}

// DMibNotGivenBack (no old engine: the new engine verifies it under `Engine: old` too).
struct CE { int m_V = 0; };
inline CE g_E;
struct CHint { CE *m_pEntry = nullptr; };
CE *n01(DMibNotGivenBack CHint &_Hint) { return [&](auto) { (void)_Hint; return &g_E; }(0); } // C
CE *n02(DMibNotGivenBack CHint &_Hint) { return [&](auto) { return _Hint.m_pEntry; }(0); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:49: warning: 'n02' is declared not to give back what '_Hint' is given (DM{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:49: warning: 'n02' is declared not to give back what '_Hint' is given (DM{{.*}}
CE *n03(DMibNotGivenBack CHint &_Hint) { CE *v = _Hint.m_pEntry; CE *r = nullptr; [&](auto v) { r = v; }(v); return r; } // W through the argument
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:117: warning: 'n03' is declared not to give back what '_Hint' is given (DM{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:117: warning: 'n03' is declared not to give back what '_Hint' is given (DM{{.*}}

// DMibSetInConstructor.
struct CN
{
	CN() { [this](auto x) { m_Fixed = x; }(1); } // C in a constructor
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:26: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
	CN(int) : m_Other([this](auto x) { m_Fixed = x; return x; }(1)) {} // C in a member initializer
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:37: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
	void c01() { [this](auto x) { m_Fixed = x; }(1); } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:32: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:32: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
	void c02() { int v = 0; [&](auto) { v = m_Fixed; }(0); (void)v; } // C a read
	void c03() { [&](auto) -> decltype(auto) { return (m_Fixed); }(0) = 1; } // W through a reference result
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:45: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:45: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
	void c04() { [&r = m_Fixed](auto) { r = 1; }(0); } // W through an init capture
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:15: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
	DMibSetInConstructor int m_Fixed = 0;
	int m_Other = 0;
	int m_G = [this](auto) { m_Fixed = 1; return 0; }(0); // C in a default member initializer
// CHECK-MESSAGES-OLD: :[[@LINE-1]]:27: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:27: warning: 'm_Fixed' is declared to change only while its object is mad{{.*}}
};
