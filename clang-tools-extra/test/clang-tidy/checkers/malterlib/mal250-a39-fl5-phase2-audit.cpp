// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=BOTH %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// After the audit of phase 2 (CONTRACTS.md §2.12, reviews/audit-phase2-1): with malterlib-cast-away-const off (the
// first run) and on (BOTH).
// F-A: a LOCAL declared DMibCastsAwayConst (a reference, a const pointer) is, for the flow rules, a formation without
// the const bit where its declaration gives it its value, as a parameter declared so is: reported there.
// F-B: at an operand bound to a parameter declared DMibCastsAwayConst, or the object of a const member function declared
// so, the view is also of the declarations the const check's peeling traces the operand back to (a pointer local
// written only by its initializer, `std::as_const`).
// FP-1: a const member function declared DMibCastsAwayConst called on an annotated collection is judged by the
// collection's sinks as its non-const signature would be (its arguments; its own const form is its twin).
#include "malterlib-actor-phase.h"
// A model collection's lookup or insertion: a part of the collection, read by its const view.
template <typename t_CResult, typename t_CObject> t_CResult fg_ModelResult(DMibReturnsPart() t_CObject const &_Object);

#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]

namespace std
{
	template <class T> constexpr T const &as_const(T &_t) noexcept { return _t; }
}

struct CObj { int m_V = 0; };
inline CObj g_Obj;
DMibStaticStorage inline CObj *g_q = &g_Obj;
inline CObj *g_qPlain = &g_Obj;
void fg_TakeCA(DMibCastsAwayConst CObj *const *_p);
void fg_TakeCARef(DMibCastsAwayConst CObj *const &_r);
void fg_TakeConst(CObj *const *_p);
template <typename tf_CType> tf_CType &fg_RemoveQualifiers(DMibReturnsPart() tf_CType const &_In)
{
	return const_cast<tf_CType &>(_In);
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'fg_RemoveQualifiers' is declared to return a part of what it is given (DMibReturnsPart), {{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:9: warning: 'fg_RemoveQualifiers' is declared to return a part of what it is given (DMibReturnsPart), {{.*}}
}

// F-A, the first rule.
void fg_A01(CObj *_pL) { DMibCastsAwayConst CObj *const &r = g_q; const_cast<CObj *&>(r) = _pL; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:62: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
void fg_A02(CObj *_pL) { DMibCastsAwayConst CObj *const *const pc = &g_q; *const_cast<CObj **>(pc) = _pL; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:69: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
void fg_A03(CObj *_pL) { DMibCastsAwayConst CObj *const &r = g_q; fg_RemoveQualifiers(r) = _pL; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:62: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
void fg_A04(CObj *_pL) { DMibCastsAwayConst CObj *const &r = g_q; [&] { const_cast<CObj *&>(r) = _pL; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:62: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
void fg_A05(CObj *_pL) { DMibCastsAwayConst CObj *const &r = g_qPlain; const_cast<CObj *&>(r) = _pL; } // C an unannotated slot (with the const check off the type-keyed fallback reports the cast: its known false positive)
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
void fg_A06() { CObj *const &r = g_q; (void)r; } // C not declared so: a const view

// F-B, the first rule.
void fg_B01() { CObj *const *pc = &g_q; fg_TakeCA(pc); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:51: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
void fg_B02() { fg_TakeCARef(std::as_const(g_q)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:30: warning: 'g_q' is declared to point to what has static storage duration (DMibStaticStorage), but is{{.*}}
void fg_B03() { CObj *const *pc = &g_q; fg_TakeConst(pc); } // C an unannotated parameter
void fg_B04() { CObj *const *pc = &g_qPlain; fg_TakeCA(pc); } // C an unannotated slot (with the const check off the type-keyed fallback reports the cast: its known false positive)

struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
inline CEntry g_Foreign;
template <typename T> struct TCPool { T *f_GetFirst() { return fg_ModelResult<T *>(*this); } };
template <typename T> struct DMibIntrusiveCollection TCFree
{
	using value_type = T;
	void f_InsertLast(T *_p);
	T *f_GetFirst() { return fg_ModelResult<T *>(*this); }
	T const *f_GetFirst() const;
	DMibCastsAwayConst void f_ClearConst() const;
	DMibCastsAwayConst void f_InsertLastConst(T *_p) const;
	DMibCastsAwayConst T *f_GetFirstCastsAway() const;
	DMibCastsAwayConst void f_Opaque() const;
};
template <typename T> struct TCPointers
{
	using value_type = T *;
	void f_Insert(T *_p);
	DMibCastsAwayConst void f_InsertConst(T *_p) const;
	void f_Clear();
	DMibCastsAwayConst void f_ClearConst() const;
};
void fg_TakeCAE(DMibCastsAwayConst CEntry *const *_p);
void fg_TakeCAERef(DMibCastsAwayConst CEntry *const &_r);

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) TCPointers<CEntry> mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;

	// F-A, the entries rule.
	void f_A01() { DMibCastsAwayConst CEntry *const &r = mp_pCur; const_cast<CEntry *&>(r) = &g_Foreign; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:55: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
	void f_A02() { DMibCastsAwayConst TCPointers<CEntry> const &r = mp_Ptrs; const_cast<TCPointers<CEntry> &>(r).f_Insert(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:66: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
	void f_A03() { DMibCastsAwayConst TCFree<CEntry> const *const pc = &mp_Free; const_cast<TCFree<CEntry> *>(pc)->f_InsertLast(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:69: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}

	// F-B, the entries rule.
	void f_B01() { CEntry *const *pc = &mp_pCur; fg_TakeCAE(pc); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
	void f_B02() { fg_TakeCAERef(std::as_const(mp_pCur)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:31: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is chang{{.*}}
	void f_B03() { TCPointers<CEntry> const *pc = &mp_Ptrs; pc->f_InsertConst(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:58: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
	void f_B04() { std::as_const(mp_Ptrs).f_InsertConst(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:54: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	void f_B05() { TCFree<CEntry> const *pc = &mp_Free; pc->f_Opaque(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:54: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or{{.*}}

	// FP-1: judged as the non-const signature.
	void f_C01() { mp_Ptrs.f_Clear(); } // C
	void f_C02() { mp_Ptrs.f_ClearConst(); } // C
	void f_C03() { mp_Ptrs.f_Insert(mp_Pool.f_GetFirst()); } // C
	void f_C04() { mp_Ptrs.f_InsertConst(mp_Pool.f_GetFirst()); } // C
	void f_C05() { mp_Free.f_InsertLastConst(mp_pCur); } // C
	void f_C06() { CEntry *p = mp_Free.f_GetFirstCastsAway(); (void)p; } // C
	void f_C07() { mp_Free.f_ClearConst(); } // C
	void f_C08() { mp_Ptrs.f_InsertConst(&g_Foreign); } // W an insert given what isn't an entry
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:39: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	void f_C09() { mp_Free.f_InsertLastConst(&g_Foreign); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:43: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
	void f_C10() { mp_Free.f_Opaque(); } // C its own const form is its twin (as before phase 2, and the old engine)
};
