// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=BOTH %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Phase 2 of malterlib-cast-away-const (CONTRACTS.md §2.12 (3)), with both checks enabled, side by side: the flow rules
// of malterlib-actor-phase have nothing to say where a cast takes const away from `this` or from the function's own
// parameter (the narrowing stays), and malterlib-cast-away-const reports those casts unless the declaration allows
// them; an argument given to a parameter declared DMibCastsAwayConst, and the object of a const member function
// declared so, is a view that isn't const for the flow rules; a cast helper's call takes the const away as a cast does.
#include "malterlib-actor-phase.h"

#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]

typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
TV g_pPlain = nullptr;
void fg_Later(void (*_f)());

// The cast helper in the framework's form.
template <typename tf_CType> tf_CType &fg_RemoveQualifiers(DMibReturnsPart() tf_CType const &_In)
{
	return const_cast<tf_CType &>(_In);
// (Assignment 92: a const_cast keeps the object: DMibReturnsPart's verification is clean; the const is this check's question.)
}

// (c) `this` of a const member function: the flow rules say nothing; the const check reports it unless declared so.
struct CHolder
{
	DMibStaticStorage TV m_p = &gc_C;
	void f_Reset() const { const_cast<CHolder *>(this)->m_p = &gc_C; } // W const check: `this` of an unannotated const member function
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:25: warning: const is taken away here from the object 'f_Reset' is called on, which its calle{{.*}}
	DMibCastsAwayConst void f_ResetDeclared() const { const_cast<CHolder *>(this)->m_p = &gc_C; } // C
	void f_Local(char const *_pL) const { const_cast<CHolder *>(this)->m_p = _pL; } // W both: the cast (const check), the store (flow)
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:40: warning: const is taken away here from the object 'f_Local' is called on, which its calle{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:75: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
};
inline CHolder const gc_Holder{};
inline CHolder g_Holder{};
void fg_Holders()
{
	g_Holder.f_ResetDeclared(); // C
	gc_Holder.f_ResetDeclared(); // W const check: an object declared const given to it
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:2: warning: 'f_ResetDeclared' is declared DMibCastsAwayConst, so the object it is called on {{.*}}
}

// (c) the function's own parameter: the flow rules say nothing; the const check reports it unless declared so.
void fg_Set(TV const *_pp) { *const_cast<TV *>(_pp) = &gc_C; } // W const check
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:31: warning: const is taken away here from what '_pp' points to, which its callers may give a{{.*}}
void fg_SetDeclared(DMibCastsAwayConst TV const *_pp) { *const_cast<TV *>(_pp) = &gc_C; } // C
void fg_Setters()
{
	fg_Set(&g_p); // C (the callee's cast is reported in the callee)
	fg_SetDeclared(&g_pPlain); // W const check: the annotation covers every level its type has const, and what g_pPlain points to is const
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:17: warning: '_pp' of 'fg_SetDeclared' is declared DMibCastsAwayConst, so what is given to it{{.*}}
	fg_SetDeclared(&g_p); // W flow: a view of g_p given where the const can be taken away (a1); const check as above
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:17: warning: '_pp' of 'fg_SetDeclared' is declared DMibCastsAwayConst, so what is given to it{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:17: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
}

// (c) fg_RemoveQualifiers in the framework's form: a cast helper's call takes the const away as a cast does (a2).
void fg_Helper(char const *_pL)
{
	fg_RemoveQualifiers(g_p) = &gc_C; // C a store into g_p of what is static
	fg_RemoveQualifiers(g_p) = _pL; // W flow: the store into g_p
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:29: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
	TV const pc = &gc_C;
	fg_RemoveQualifiers(pc) = _pL; // W const check: a local declared const
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:2: warning: const is taken away here from 'pc', which is declared const, so changing it thro{{.*}}
}

// (c) TCPackedMap::f_Remove(T const *)'s form: the const removed from what the caller gives.
template <typename T> struct TCPackedMap
{
	void fp_RemoveImpl(T *_p);
	void f_Remove(T const *_p) { fp_RemoveImpl(const_cast<T *>(_p)); } // W const check: its own parameter
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:45: warning: const is taken away here from what '_p' points to, which its callers may give as{{.*}}
	void f_RemoveDeclared(DMibCastsAwayConst T const *_p) { fp_RemoveImpl(const_cast<T *>(_p)); } // C
};
void fg_Maps(TCPackedMap<TV> &_Map, TV const *_p)
{
	_Map.f_Remove(_p); // C
	_Map.f_RemoveDeclared(&g_p); // W flow: a view of g_p given where the const can be taken away (a1); const check: what g_p points to is const
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:24: warning: '_p' of 'f_RemoveDeclared' is declared DMibCastsAwayConst, so what is given to i{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:24: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
}

// (d) gap 1: a reference to const captured into a closure called later and cast back inside.
void fg_Captured(char const *_pL)
{
	TV const &r = g_p;
	auto Later = [&r, _pL] { const_cast<TV &>(r) = _pL; }; // W const check: the captured reference isn't traced into the closure
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:27: warning: const is taken away here from what 'r' refers to, which it may have been given a{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:49: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what {{.*}}
	Later();
}

// (d) gap 2: a callee casting the const off its own parameter: reported in the callee (fg_Set above).

// (d) gap 3: a const view sent through `void` and through an integer.
void fg_ThroughVoid(char const *_pL)
{
	void const *pv = &g_p; // W flow: the view converted to `void const *` (the old engine's formation)
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:19: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
	*static_cast<TV *>(const_cast<void *>(pv)) = _pL; // W flow: the cast's view of g_p, traced through pv, stored through
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:3: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
}
void fg_ThroughInteger(char const *_pL)
{
	__UINTPTR_TYPE__ u = reinterpret_cast<__UINTPTR_TYPE__>(static_cast<TV const *>(&g_p)); // C a view made const
	*reinterpret_cast<TV *>(u) = _pL; // W const check: a pointer made from an integer not declared to hold one
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:3: warning: a pointer to non-const is made here from 'u', an integer that isn't declared to {{.*}}
}
