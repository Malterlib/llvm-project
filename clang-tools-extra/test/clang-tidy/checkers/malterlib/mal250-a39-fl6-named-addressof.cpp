// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase,malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-thread-local-storage.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase,malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old, malterlib-thread-local-storage.Engine: old}}" -- -I %S/Inputs

// After the audit of the three rules before acceptance (reviews/audit-three-rules-1 F-A1): a function NAMED like an
// address-of helper (`addressof`, `__addressof`, `fg_AddressOf`, in any namespace, a member function too, with one
// argument) takes the address of its argument for the lowering as it does for the effects pass and the old engine
// (isAddressOfCall): the call is given the argument's address, so a store through its result can be a store into the
// argument, and a local given so is taken (its stores prove nothing). What it gives is a call's result: only clang's
// address-of (isBuiltinAddressOf, the old engine's value form) is `&`. Every rule.
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);
namespace std { template <class T> constexpr T *addressof(T &_t) noexcept { return __builtin_addressof(_t); } }
namespace NU { template <class T> T *addressof(T &_x) { return __builtin_addressof(_x); } }
namespace NV { template <class T> T *addressof(T &_x); }
namespace NW { template <class T> T *fg_AddressOf(T &_x); }
namespace NX { template <class T> T *__addressof(T &_x); }
struct CM { template <class T> T *addressof(T &_x); };
struct CS { template <class T> static T *addressof(T &_x); };
namespace NY { template <class T> T *addressof(T &_x, int _i); }

// DMibStaticStorage.
struct CPart { int m_V; CPart *m_pNext; };
inline CPart g_Other;
DMibStaticStorage inline CPart *g_pStatic = &g_Other;
inline CPart *g_pSlot = nullptr;
namespace NZ { inline CPart **addressof(CPart *&) { return &g_pSlot; } }
void fg_S1(CPart *_pL) { CPart *q = &g_Other; *NU::addressof(q) = _pL; g_pStatic = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:84: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:84: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S2(CPart *_pL) { CPart *q = &g_Other; *NV::addressof(q) = _pL; g_pStatic = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:84: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:84: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S3(CPart *_pL) { CPart *q = &g_Other; *NW::fg_AddressOf(q) = _pL; g_pStatic = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:87: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:87: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S4(CPart *_pL) { CPart *q = &g_Other; *NX::__addressof(q) = _pL; g_pStatic = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:86: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:86: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S5(CPart *_pL) { CPart *q = &g_Other; CM o; *o.addressof(q) = _pL; g_pStatic = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:88: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:88: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S6(CPart *_pL) { CPart *q = &g_Other; *CS::addressof(q) = _pL; g_pStatic = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:84: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:84: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S7(CPart *_pL) { CPart *q = &g_Other; *NY::addressof(q, 1) = _pL; g_pStatic = q; } // W two arguments: a call given q by reference
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:87: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:87: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S8(CPart *_pL) { CPart *q = &g_Other; CPart **pp = NU::addressof(q); *pp = _pL; g_pStatic = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:101: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:101: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S9(CPart *_pL) { CPart *q = &g_Other; *std::addressof(q) = _pL; g_pStatic = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:85: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:85: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S10(CPart *_pL) { CPart *q = &g_Other; *NZ::addressof(q) = _pL; g_pStatic = q; } // W by its name, what it returns isn't asked
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:85: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:85: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S11() { CPart *q = nullptr; *NU::addressof(q) = &g_Other; g_pStatic = q; } // W correct code, reported by both: a local whose address is taken is proven by nothing
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:79: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:79: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S12() { CPart *q = &g_Other; (void)NZ::addressof(q); g_pStatic = q; } // W correct code, reported by both: its address is taken
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:74: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S13() { g_pStatic = NU::addressof(g_Other); } // W what a function only named so gives is a call's result (the old engine's value form is clang's address-of)
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:29: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:29: warning: 'g_pStatic' is declared to point to what has static storage duration (DMibStaticStorage), {{.*}}
void fg_S14() { g_pStatic = std::addressof(g_Other); } // C clang's address-of

// DMibActorEntriesOf.
struct CE { int m_V; };
inline CE g_Foreign;
template <typename T> struct TCPoolA { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPoolA<CE> mp_Pool;
	DMibActorEntriesOf(mp_Pool) CE *mp_pCur = nullptr;
	void f_E1(CE *_pForeign) { CE *q = mp_Pool.f_GetFirst(); *NU::addressof(q) = _pForeign; mp_pCur = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:100: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:100: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
	void f_E2() { CE *q = mp_Pool.f_GetFirst(); *NW::fg_AddressOf(q) = &g_Foreign; mp_pCur = q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:91: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:91: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is {{.*}}
};

// DMibReturnsThreadLocal.
struct CPlain { int m_V; };
thread_local CPlain t_X;
inline CPlain g_Shared;
DMibReturnsThreadLocal CPlain *fg_T1() { CPlain *p = &t_X; *NU::addressof(p) = &g_Shared; return p; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:98: warning: 'fg_T1' is declared to return thread-local data of the thread that calls it (DMibReturnsTh{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:98: warning: 'fg_T1' is declared to return thread-local data of the thread that calls it (DMibReturnsTh{{.*}}
DMibReturnsThreadLocal CPlain *fg_T2() { CPlain *p = &t_X; *NW::fg_AddressOf(p) = &g_Shared; return p; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:101: warning: 'fg_T2' is declared to return thread-local data of the thread that calls it (DMibReturnsTh{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:101: warning: 'fg_T2' is declared to return thread-local data of the thread that calls it (DMibReturnsTh{{.*}}

// DMibReturnsPart.
CPart *fg_P1(DMibReturnsPart() CPart *_p) { *NU::addressof(_p) = &g_Other; return _p; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:83: warning: 'fg_P1' is declared to return a part of what it is given (DMibReturnsPart), but what it re{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:83: warning: 'fg_P1' is declared to return a part of what it is given (DMibReturnsPart), but what it re{{.*}}
CPart *fg_P2(DMibReturnsPart() CPart *_p) { CPart *q = _p; *NX::__addressof(q) = &g_Other; return q; } // W
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:99: warning: 'fg_P2' is declared to return a part of what it is given (DMibReturnsPart), but what it re{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:99: warning: 'fg_P2' is declared to return a part of what it is given (DMibReturnsPart), but what it re{{.*}}
