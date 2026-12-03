// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=BOTH %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Assignment 29: the third audit's hand cases p1s.cpp (reviews/audit-entries-3/var/), run by both engines; `//@ W` marks
// wrong code, `//@ C` correct code. F-A and F-B cases are reported by both engines.
// Audit entries-3, part 1 on the first rule (DMibStaticStorage).
#include "malterlib-actor-phase.h"
#include <type_traits>
#include <initializer_list>
typedef char const *TV;
typedef unsigned long TUPtr;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
TV g_q = &gc_C;
bool fg_B();
void fg_Nop();
void fg_TakeSlot(TV *_p);
TV *fg_OpaqueUnconst(TV const *_p);
struct CS { DMibStaticStorage TV m_p = &gc_C; TV m_q = &gc_C; };
struct CSHolder { CS m_S; };
struct SR { TV const &m_r; };

//@ W s01-void-roundtrip
void s01(char const *_pL) { TV const *pc = (fg_Nop(), &g_p); void *pv = const_cast<void *>(static_cast<void const *>(pc)); *static_cast<TV *>(pv) = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:73: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-5]]:73: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
//@ W s02-integer-roundtrip
void s02(char const *_pL) { TV const *pc = (fg_Nop(), &g_p); TUPtr u = reinterpret_cast<TUPtr>(pc); *reinterpret_cast<TV *>(u) = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:102: warning: a pointer to non-const is made here from 'u', an integer that isn't declared to {{.*}}
//@ W s03-union
void s03(char const *_pL) { union { TV const *pc; TV *p; } u; u.pc = (fg_Nop(), &g_p); *u.p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:81: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:47: warning: 'pc' holds a pointer to const in a union with 'p', through which it is read back{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:70: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
//@ W s04-memcpy
void s04(char const *_pL) { TV const *pc = (fg_Nop(), &g_p); TV *p; memcpy(&p, &pc, sizeof p); *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:69: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non{{.*}}
//@ W s05-bit-cast
void s05(char const *_pL) { TV const *pc = (fg_Nop(), &g_p); *__builtin_bit_cast(TV *, pc) = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:63: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non{{.*}}
//@ W s06-two-levels
void s06(char const *_pL) { TV const *pc = (fg_Nop(), &g_p); TV const *const *ppc = &pc; **const_cast<TV **>(ppc) = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:92: warning: const is taken away here from what 'pc' points to, which it may have been given {{.*}}
//@ W s07-opaque-unconst
void s07(char const *_pL) { TV const *pc = (fg_Nop(), &g_p); *fg_OpaqueUnconst(pc) = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
//@ W s08-unconst-object-slot-local
void s08(CS const &_s, char const *_pL) { TV *p = &const_cast<CS &>(_s).m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:52: warning: const is taken away here from what '_s' refers to, which its callers may give as{{.*}}
//@ W s09-unconst-object-slot-given
void s09(CS const &_s) { fg_TakeSlot(&const_cast<CS &>(_s).m_p); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:38: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:38: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:38: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:39: warning: const is taken away here from what '_s' refers to, which its callers may give as{{.*}}
//@ W s10-unconst-object-slot-reference
void s10(CS const &_s, char const *_pL) { TV &r = const_cast<CS &>(_s).m_p; r = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:51: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:51: warning: const is taken away here from what '_s' refers to, which its callers may give as{{.*}}
//@ W s11-unconst-holder-slot-local
void s11(CSHolder const *_ps, char const *_pL) { TV *p = &const_cast<CSHolder *>(_ps)->m_S.m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:58: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:58: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:58: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:59: warning: const is taken away here from what '_ps' points to, which its callers may give a{{.*}}
//@ W s12-unconst-object-store
void s12(CS const &_s, char const *_pL) { const_cast<CS &>(_s).m_p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:70: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is give{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:43: warning: const is taken away here from what '_s' refers to, which its callers may give as{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:70: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
//@ W s13-cstyle-object-slot-local
void s13(CS const *_ps, char const *_pL) { TV *p = &((CS *)_ps)->m_p; *p = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:52: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:54: warning: const is taken away here from what '_ps' points to, which its callers may give a{{.*}}
//@ W s14-reference-member
void s14(char const *_pL) { SR s{(fg_Nop(), g_p)}; const_cast<TV &>(s.m_r) = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:52: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-2]]:52: warning: const is taken away here from what 'm_r' refers to, which it may have been given{{.*}}
//@ W s15-reinterpret-local-address
void s15(char const *_pL) { TV const *pc = (fg_Nop(), &g_p); **reinterpret_cast<TV **>(reinterpret_cast<char *>(&pc)) = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:55: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:44: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
//@ W s16-default-argument-view
void fs_DA(char const *_pL, TV const *_pc = (fg_Nop(), &g_p)) { *const_cast<TV *>(_pc) = _pL; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:56: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:45: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:66: warning: const is taken away here from what '_pc' points to, which its callers may give a{{.*}}
//@ W s17-static-member-function-unconst
struct CSS { DMibStaticStorage TV m_p = &gc_C; void f_Set(char const *_pL) const { TV *p = &const_cast<CSS *>(this)->m_p; *p = _pL; } };
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:92: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:92: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed o{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-3]]:92: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorag{{.*}}
// CHECK-MESSAGES-BOTH: :[[@LINE-4]]:93: warning: const is taken away here from the object 'f_Set' is called on, which its callers{{.*}}
//@ C c01-unconst-object-other-member
void c01(CS const &_s, char const *_pL) { TV *p = &const_cast<CS &>(_s).m_q; *p = _pL; }
// CHECK-MESSAGES-BOTH: :[[@LINE-1]]:52: warning: const is taken away here from what '_s' refers to, which its callers may give as{{.*}}
//@ C c02-end
void c02() {}
