// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=STORAGE -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=KEEPS -std=c++23-or-later %s malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 351, thread-local finding 1 and entries-of finding 2: misplaced
// annotations by one table (PROOF-AUDIT): each annotation of this work on a
// declaration kind it isn't for (a parameter, a variable, a field, a function,
// a type alias, a class, an enum) is reported once at the declaration and
// credits nothing; each annotation is written below on each kind, on the
// kinds it is for silently. A fact known on a template's pattern (`=
// delete`, `= default`) is reported on the pattern once, whether or not the
// template is instantiated (every warning here is pinned; the matrix lines
// carry no W/C marks).
#include "malterlib-actor-phase.h"
struct CE { int m_V; };
inline CE g_E;
void fg_ParamSI(DMibSetInConstructor CE *_p);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:42: warning: '_p' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for: it cr{{.*}}
DMibSetInConstructor CE *g_pVarSI = &g_E;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: 'g_pVarSI' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for:{{.*}}
void fg_LocalSI() { DMibSetInConstructor CE *pLocal = &g_E; (void)pLocal; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:46: warning: 'pLocal' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for: i{{.*}}
DMibSetInConstructor CE *fg_FuncSI();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: 'fg_FuncSI' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for{{.*}}
struct CHolderSI : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibSetInConstructor CE *m_pField = nullptr; void f_Param(DMibSetInConstructor CE *_p); DMibSetInConstructor CE *f_Member(); };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:169: warning: '_p' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for: it cr{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:199: warning: 'f_Member' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for:{{.*}}
using CAliasSI DMibSetInConstructor = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasSI' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for {{.*}}
struct DMibSetInConstructor CClassSI { int m_X; };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:29: warning: 'CClassSI' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for {{.*}}
enum DMibSetInConstructor EKindSI { EKindSI_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:27: warning: 'EKindSI' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't for ({{.*}}
void fg_ParamEO(DMibActorEntriesOf(mp_Pool) CE *_p);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:49: warning: '_p' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but only a member, or a parameter of a mem{{.*}}
DMibActorEntriesOf(mp_Pool) CE *g_pVarEO = &g_E;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:33: warning: 'g_pVarEO' is declared to hold entries (DMibActorEntriesOf), but only a member, a parameter of a member functi{{.*}}
void fg_LocalEO() { DMibActorEntriesOf(mp_Pool) CE *pLocal = &g_E; (void)pLocal; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:53: warning: 'pLocal' is declared to hold entries (DMibActorEntriesOf), but only a member, a parameter of a member function{{.*}}
DMibActorEntriesOf(mp_Pool) CE *fg_FuncEO();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:33: warning: 'fg_FuncEO' is declared to give an entry (DMibActorEntriesOf), but only a non-static member function without a{{.*}}
struct CHolderEO : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibActorEntriesOf(mp_Pool) CE *m_pField = nullptr; void f_Param(DMibActorEntriesOf(mp_Pool) CE *_p); DMibActorEntriesOf(mp_Pool) CE *f_Member(); };
using CAliasEO DMibActorEntriesOf(mp_Pool) = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasEO' is declared with an annotation ('malterlib-actor-entries-of') on a declaration kind it isn't for (a{{.*}}
struct DMibActorEntriesOf(mp_Pool) CClassEO { int m_X; };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:36: warning: 'CClassEO' is declared with an annotation ('malterlib-actor-entries-of') on a declaration kind it isn't for (a{{.*}}
enum DMibActorEntriesOf(mp_Pool) EKindEO { EKindEO_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:34: warning: 'EKindEO' is declared with an annotation ('malterlib-actor-entries-of') on a declaration kind it isn't for (a {{.*}}
void fg_ParamSS(DMibStaticStorage CE *_p);
DMibStaticStorage CE *g_pVarSS = &g_E;
void fg_LocalSS() { DMibStaticStorage CE *pLocal = &g_E; (void)pLocal; }
DMibStaticStorage CE *fg_FuncSS();
struct CHolderSS : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibStaticStorage CE *m_pField = nullptr; void f_Param(DMibStaticStorage CE *_p); DMibStaticStorage CE *f_Member(); };
using CAliasSS DMibStaticStorage = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasSS' is declared with an annotation ('malterlib-static-storage') on a declaration kind it isn't for (a t{{.*}}
struct DMibStaticStorage CClassSS { int m_X; };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: 'CClassSS' is declared with an annotation ('malterlib-static-storage') on a declaration kind it isn't for (a t{{.*}}
enum DMibStaticStorage EKindSS { EKindSS_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'EKindSS' is declared with an annotation ('malterlib-static-storage') on a declaration kind it isn't for (a ty{{.*}}
void fg_ParamRP(DMibReturnsPart() CE *_p);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:39: warning: '_p' is declared to be what 'fg_ParamRP' returns a part of (DMibReturnsPart), but 'fg_ParamRP' returns 'void',{{.*}}
DMibReturnsPart() CE *g_pVarRP = &g_E;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'g_pVarRP' is declared with an annotation ('malterlib-returns-part') on a declaration kind it isn't for: it cr{{.*}}
void fg_LocalRP() { DMibReturnsPart() CE *pLocal = &g_E; (void)pLocal; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:43: warning: 'pLocal' is declared with an annotation ('malterlib-returns-part') on a declaration kind it isn't for: it cred{{.*}}
DMibReturnsPart() CE *fg_FuncRP();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'fg_FuncRP' is declared to return a part of the object it is called on (DMibReturnsPart), but it is called on {{.*}}
struct CHolderRP : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibReturnsPart() CE *m_pField = nullptr; void f_Param(DMibReturnsPart() CE *_p); DMibReturnsPart() CE *f_Member(); };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:108: warning: 'm_pField' is declared with an annotation ('malterlib-returns-part') on a declaration kind it isn't for: it cr{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:163: warning: '_p' is declared to be what 'f_Param' returns a part of (DMibReturnsPart), but 'f_Param' returns 'void', which{{.*}}
using CAliasRP DMibReturnsPart() = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasRP' is declared with an annotation ('malterlib-returns-part') on a declaration kind it isn't for (a typ{{.*}}
struct DMibReturnsPart() CClassRP { int m_X; };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: 'CClassRP' is declared with an annotation ('malterlib-returns-part') on a declaration kind it isn't for (a typ{{.*}}
enum DMibReturnsPart() EKindRP { EKindRP_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'EKindRP' is declared with an annotation ('malterlib-returns-part') on a declaration kind it isn't for (a type{{.*}}
void fg_ParamKG(DMibKeepsGivenFunction CE *_p);
DMibKeepsGivenFunction CE *g_pVarKG = &g_E;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:28: warning: 'g_pVarKG' is declared with an annotation ('malterlib-keeps-given-function') on a declaration kind it isn't fo{{.*}}
void fg_LocalKG() { DMibKeepsGivenFunction CE *pLocal = &g_E; (void)pLocal; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:48: warning: 'pLocal' is declared with an annotation ('malterlib-keeps-given-function') on a declaration kind it isn't for:{{.*}}
DMibKeepsGivenFunction CE *fg_FuncKG();
// CHECK-MESSAGES-KEEPS: :[[@LINE-1]]:28: warning: 'fg_FuncKG' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has no parameter that c{{.*}}
struct CHolderKG : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibKeepsGivenFunction CE *m_pField = nullptr; void f_Param(DMibKeepsGivenFunction CE *_p); DMibKeepsGivenFunction CE *f_Member(); };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:113: warning: 'm_pField' is declared with an annotation ('malterlib-keeps-given-function') on a declaration kind it isn't fo{{.*}}
// CHECK-MESSAGES-KEEPS: :[[@LINE-2]]:205: warning: 'f_Member' is declared to keep the callable it is given (DMibKeepsGivenFunction), but has no parameter that ca{{.*}}
using CAliasKG DMibKeepsGivenFunction = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasKG' is declared with an annotation ('malterlib-keeps-given-function') on a declaration kind it isn't fo{{.*}}
struct DMibKeepsGivenFunction CClassKG { int m_X; };
enum DMibKeepsGivenFunction EKindKG { EKindKG_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:29: warning: 'EKindKG' is declared with an annotation ('malterlib-keeps-given-function') on a declaration kind it isn't for{{.*}}
void fg_ParamRT(DMibReturnsThreadLocal CE *_p);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:44: warning: '_p' is declared with an annotation ('malterlib-returns-thread-local') on a declaration kind it isn't for: it {{.*}}
DMibReturnsThreadLocal CE *g_pVarRT = &g_E;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:28: warning: 'g_pVarRT' is declared with an annotation ('malterlib-returns-thread-local') on a declaration kind it isn't fo{{.*}}
void fg_LocalRT() { DMibReturnsThreadLocal CE *pLocal = &g_E; (void)pLocal; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:48: warning: 'pLocal' is declared with an annotation ('malterlib-returns-thread-local') on a declaration kind it isn't for:{{.*}}
DMibReturnsThreadLocal CE *fg_FuncRT();
struct CHolderRT : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibReturnsThreadLocal CE *m_pField = nullptr; void f_Param(DMibReturnsThreadLocal CE *_p); DMibReturnsThreadLocal CE *f_Member(); };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:113: warning: 'm_pField' is declared with an annotation ('malterlib-returns-thread-local') on a declaration kind it isn't fo{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:173: warning: '_p' is declared with an annotation ('malterlib-returns-thread-local') on a declaration kind it isn't for: it {{.*}}
using CAliasRT DMibReturnsThreadLocal = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasRT' is declared with an annotation ('malterlib-returns-thread-local') on a declaration kind it isn't fo{{.*}}
struct DMibReturnsThreadLocal CClassRT { int m_X; };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:31: warning: 'CClassRT' is declared with an annotation ('malterlib-returns-thread-local') on a declaration kind it isn't fo{{.*}}
enum DMibReturnsThreadLocal EKindRT { EKindRT_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:29: warning: 'EKindRT' is declared with an annotation ('malterlib-returns-thread-local') on a declaration kind it isn't for{{.*}}
void fg_ParamRG(DMibReturnsGivenThreadLocal CE *_p);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:49: warning: '_p' is declared with an annotation ('malterlib-returns-given-thread-local') on a declaration kind it isn't fo{{.*}}
DMibReturnsGivenThreadLocal CE *g_pVarRG = &g_E;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:33: warning: 'g_pVarRG' is declared with an annotation ('malterlib-returns-given-thread-local') on a declaration kind it is{{.*}}
void fg_LocalRG() { DMibReturnsGivenThreadLocal CE *pLocal = &g_E; (void)pLocal; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:53: warning: 'pLocal' is declared with an annotation ('malterlib-returns-given-thread-local') on a declaration kind it isn'{{.*}}
DMibReturnsGivenThreadLocal CE *fg_FuncRG();
struct CHolderRG : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibReturnsGivenThreadLocal CE *m_pField = nullptr; void f_Param(DMibReturnsGivenThreadLocal CE *_p); DMibReturnsGivenThreadLocal CE *f_Member(); };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:118: warning: 'm_pField' is declared with an annotation ('malterlib-returns-given-thread-local') on a declaration kind it is{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:183: warning: '_p' is declared with an annotation ('malterlib-returns-given-thread-local') on a declaration kind it isn't fo{{.*}}
using CAliasRG DMibReturnsGivenThreadLocal = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasRG' is declared with an annotation ('malterlib-returns-given-thread-local') on a declaration kind it is{{.*}}
struct DMibReturnsGivenThreadLocal CClassRG { int m_X; };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:36: warning: 'CClassRG' is declared with an annotation ('malterlib-returns-given-thread-local') on a declaration kind it is{{.*}}
enum DMibReturnsGivenThreadLocal EKindRG { EKindRG_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:34: warning: 'EKindRG' is declared with an annotation ('malterlib-returns-given-thread-local') on a declaration kind it isn{{.*}}
void fg_ParamIL(DMibIntrusiveLink CE *_p);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:39: warning: '_p' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for: it credit{{.*}}
DMibIntrusiveLink CE *g_pVarIL = &g_E;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'g_pVarIL' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for: it {{.*}}
void fg_LocalIL() { DMibIntrusiveLink CE *pLocal = &g_E; (void)pLocal; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:43: warning: 'pLocal' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for: it cr{{.*}}
DMibIntrusiveLink CE *fg_FuncIL();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'fg_FuncIL' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for: it{{.*}}
struct CHolderIL : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibIntrusiveLink CE *m_pField = nullptr; void f_Param(DMibIntrusiveLink CE *_p); DMibIntrusiveLink CE *f_Member(); };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:108: warning: 'm_pField' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for: it {{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:163: warning: '_p' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for: it credit{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-3]]:190: warning: 'f_Member' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for: it {{.*}}
using CAliasIL DMibIntrusiveLink = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasIL' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for (a t{{.*}}
struct DMibIntrusiveLink CClassIL { int m_X; };
enum DMibIntrusiveLink EKindIL { EKindIL_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'EKindIL' is declared with an annotation ('malterlib-intrusive-link') on a declaration kind it isn't for (a ty{{.*}}
void fg_ParamIC(DMibIntrusiveCollection CE *_p);
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:45: warning: '_p' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't for: it {{.*}}
DMibIntrusiveCollection CE *g_pVarIC = &g_E;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:29: warning: 'g_pVarIC' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't fo{{.*}}
void fg_LocalIC() { DMibIntrusiveCollection CE *pLocal = &g_E; (void)pLocal; }
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:49: warning: 'pLocal' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't for:{{.*}}
DMibIntrusiveCollection CE *fg_FuncIC();
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:29: warning: 'fg_FuncIC' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't f{{.*}}
struct CHolderIC : CPhaseActor { DMibActorEntries(Destroy) TCLinkedList<CE> mp_Pool; DMibIntrusiveCollection CE *m_pField = nullptr; void f_Param(DMibIntrusiveCollection CE *_p); DMibIntrusiveCollection CE *f_Member(); };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:114: warning: 'm_pField' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't fo{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:175: warning: '_p' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't for: it {{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-3]]:208: warning: 'f_Member' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't fo{{.*}}
using CAliasIC DMibIntrusiveCollection = CE *;
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CAliasIC' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't fo{{.*}}
struct DMibIntrusiveCollection CClassIC { int m_X; };
enum DMibIntrusiveCollection EKindIC { EKindIC_A };
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:30: warning: 'EKindIC' is declared with an annotation ('malterlib-intrusive-collection') on a declaration kind it isn't for{{.*}}
// The template shapes: a member with no body of its own in a class template
// instantiated implicitly, explicitly and never, a member template, a
// defaulted operator.
struct CTEntry { int m_Value = 0; };
template <typename T> struct TCImplicit : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, T> mp_Pool;
	DMibActorEntriesOf(mp_Pool) T *f_Deleted() = delete; // W (not reported by 81043598c645)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:33: warning: 'f_Deleted' is declared DMibActorEntriesOf, but has no body of its own to verify, being defaulted or deleted, {{.*}}
	DMibStaticStorage T *f_DeletedStatic() = delete; // W (not reported by 81043598c645)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'f_DeletedStatic' is declared DMibStaticStorage, but has no body of its own to verify, being defaulted or dele{{.*}}
};
TCImplicit<CTEntry> g_Implicit;
template <typename T> struct TCExplicit : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, T> mp_Pool;
	DMibActorEntriesOf(mp_Pool) T *f_Deleted() = delete; // W (not reported by 81043598c645)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:33: warning: 'f_Deleted' is declared DMibActorEntriesOf, but has no body of its own to verify, being defaulted or deleted, {{.*}}
};
template struct TCExplicit<CTEntry>;
template <typename T> struct TCNever : CPhaseActor
{
	DMibStaticStorage T *f_DeletedStatic() = delete; // W (not reported by 81043598c645): never instantiated
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:23: warning: 'f_DeletedStatic' is declared DMibStaticStorage, but has no body of its own to verify, being defaulted or dele{{.*}}
};
struct CMemberTemplate : CPhaseActor
{
	DMibActorEntries(Destroy) TCMap<int, CTEntry> mp_Pool;
	template <typename T> DMibActorEntriesOf(mp_Pool) CTEntry *f_DeletedT() = delete; // W (not reported by 81043598c645)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:61: warning: 'f_DeletedT' is declared DMibActorEntriesOf, but has no body of its own to verify, being defaulted or deleted,{{.*}}
};
template <typename T> struct TCH
{
	DMibReturnsPart() TCH &operator = (TCH const &) = default; // W (not reported by 81043598c645)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:25: warning: 'operator=' is declared DMibReturnsPart, but has no body of its own to verify, being defaulted or deleted, whi{{.*}}
	T m_Value;
};
TCH<int> g_H;
