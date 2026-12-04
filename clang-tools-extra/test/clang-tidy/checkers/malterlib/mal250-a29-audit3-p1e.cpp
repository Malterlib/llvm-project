// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=NEW %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OLD %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: old}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=BOTH %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs
// With the const check enabled, it reports three casts of the helpers in the header too. The BOTH run's pins are
// -DAG: clang-tidy sorts its warnings by file path, and the header sorts before this file on one system, after on
// another.
// CHECK-MESSAGES-BOTH-DAG: mal250-a29-h3.h:133:80: warning: the bytes of a pointer to const are copied here into a pointer{{.*}}
// CHECK-MESSAGES-BOTH-DAG: mal250-a29-h3.h:139:63: warning: const is taken away here from what '_p' points to{{.*}}
// CHECK-MESSAGES-BOTH-DAG: mal250-a29-h3.h:140:57: warning: const is taken away here from what '_p' points to{{.*}}

// Assignment 29: the third audit's hand cases p1e.cpp (reviews/audit-entries-3/var/), run by both engines; `//@ W` marks
// wrong code, `//@ C` correct code. F-A and F-B cases are reported by both engines.
// Audit entries-3, part 1 on the second rule: other ways back from a const view to a writable one.
#include "mal250-a29-h3.h"
void fg_TakeRR(CEntry *&&_r);
#define DUnconst(d_p) const_cast<CEntry **>(d_p)
typedef CEntry **TPP;
struct SP { CEntry *const *m_pc; };
struct SR { CEntry *const &m_r; };
struct SPC { TPC const *m_pc; };
struct SRC { TPC const &m_r; };
struct CUnconstConv { CEntry *const *m_pc; operator CEntry **() const { return const_cast<CEntry **>(m_pc); } };
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:80: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:80: warning: const is taken away here from what 'm_pc' points to, which it may have been give{{.*}}
struct CDMI { CEntry *const *m_pc; CEntry **m_p = const_cast<CEntry **>(m_pc); };
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:51: warning: const is taken away here from what 'm_pc' points to, which it may have been give{{.*}}

struct CApp : CPhaseActor
{
	DMibActorEntries(Destroy) TPool mp_Pool;
	DMibActorEntriesOf(mp_Pool) TIC mp_Free;
	DMibActorEntriesOf(mp_Pool) TPC mp_Ptrs;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCur = nullptr;
	CEntry *mp_pOther = nullptr;
	TIC mp_OtherFree;
	TPC mp_OtherPtrs;

	//@ W i01-void-roundtrip-local
	void i01() { CEntry *const *pc = (fg_Nop(), &mp_pCur); void *pv = const_cast<void *>(static_cast<void const *>(pc)); *static_cast<CEntry **>(pv) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:68: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:68: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i02-void-roundtrip-oneexpr
	void i02() { *static_cast<CEntry **>(const_cast<void *>(static_cast<void const *>((fg_Nop(), &mp_pCur)))) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:16: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:84: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:110: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-4]]:95: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:16: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-6]]:84: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-7]]:110: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i03-void-const-direct
	void i03() { void const *pv = &mp_pCur; *static_cast<CEntry **>(const_cast<void *>(pv)) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:32: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:32: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:32: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:43: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i04-char-roundtrip
	void i04() { char const *pb = reinterpret_cast<char const *>((fg_Nop(), &mp_pCur)); *reinterpret_cast<CEntry **>(const_cast<char *>(pb)) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:32: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:74: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:87: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:32: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:87: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i05-integer-roundtrip
	void i05() { CEntry *const *pc = (fg_Nop(), &mp_pCur); TUPtr u = reinterpret_cast<TUPtr>(pc); *reinterpret_cast<CEntry **>(u) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:97: warning: a pointer to non-const is made here from 'u', an integer that isn't declared to {{.*}}
	//@ W i06-union
	void i06() { union { CEntry *const *pc; CEntry **p; } u; u.pc = (fg_Nop(), &mp_pCur); *u.p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:77: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:38: warning: 'pc' holds a pointer to const in a union with 'p', through which it is read back{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:66: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i07-memcpy
	void i07() { CEntry *const *pc = (fg_Nop(), &mp_pCur); CEntry **p; memcpy(&p, &pc, sizeof p); *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:69: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non{{.*}}
	//@ W i08-std-bit-cast
	void i08() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *std::bit_cast<CEntry **>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:58: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non{{.*}}
	//@ W i09-builtin-bit-cast
	void i09() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *__builtin_bit_cast(CEntry **, pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:58: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non{{.*}}
	//@ W i10-reinterpret-local-address
	void i10() { CEntry *const *pc = (fg_Nop(), &mp_pCur); **reinterpret_cast<CEntry ***>(reinterpret_cast<char *>(&pc)) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i11-lambda-unconst
	void i11() { auto fUnc = [](CEntry *const *_p) { return const_cast<CEntry **>(_p); }; *fUnc((fg_Nop(), &mp_pCur)) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:94: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:105: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:58: warning: const is taken away here from what '_p' points to, which its callers may give as{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:94: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i12-local-class-conversion
	void i12() { CEntry **p = CUnconstConv{(fg_Nop(), &mp_pCur)}; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:52: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:41: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i13-dmi
	void i13() { CDMI d{(fg_Nop(), &mp_pCur)}; *d.m_p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:22: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:33: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:22: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i14-template-param-cast
	template <class TT> void fp_T() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<TT>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:56: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:79: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:67: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:56: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:79: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	void i14() { fp_T<CEntry **>(); }
	//@ W i15-template-helper-visible
	void i15() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *fg_TUnconst<CEntry *>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i16-macro
	void i16() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *DUnconst(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i17-typedef-target
	void i17() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<TPP>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i18-decltype-target
	void i18() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<decltype(mp_pOther) *>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i19-remove-const-target
	void i19() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<std::remove_const_t<CEntry *const> *>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i20-ref-of-deref
	void i20() { CEntry *const *pc = (fg_Nop(), &mp_pCur); const_cast<CEntry *&>(*pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i21-rvalue-ref
	void i21() { CEntry *const *pc = (fg_Nop(), &mp_pCur); fg_TakeRR(const_cast<CEntry *&&>(*pc)); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:67: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:67: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i22-two-levels
	void i22() { CEntry *const *pc = (fg_Nop(), &mp_pCur); CEntry *const *const *ppc = &pc; **const_cast<CEntry ***>(ppc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:92: warning: const is taken away here from what 'pc' points to, which it may have been given {{.*}}
	//@ W i23-two-levels-direct
	void i23() { CEntry *const *pc = &mp_pCur; CEntry *const *const *ppc = &pc; **const_cast<CEntry ***>(ppc) = &g_Foreign; }
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-1]]:80: warning: const is taken away here from what 'pc' points to, which it may have been given {{.*}}
	//@ W i24-addr-deref
	void i24() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<CEntry **>(&*pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i25-conditional-of-views
	void i25() { CEntry *const *pc1 = (fg_Nop(), &mp_pCur); CEntry *const *pc2 = &mp_pOther; *const_cast<CEntry **>(fg_B() ? pc1 : pc2) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:36: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:92: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:47: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:36: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:92: warning: const is taken away here from what 'pc1' points to, which it may have been given{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-6]]:92: warning: const is taken away here from what 'pc2' points to, which it may have been given{{.*}}
	//@ W i26-const-accessor-slot-ref
	void i26() { const_cast<CEntry *&>(std::as_const(mp_Ptrs).f_Slot(0)) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:15: warning: const is taken away here from what 'f_Slot' returns, which isn't declared to be {{.*}}
	//@ W i27-const-accessor-collection
	TPC const &fp_PtrsC() const { return mp_Ptrs; }
	void i27() { const_cast<TPC &>(fp_PtrsC()).f_Insert(&g_Foreign); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:15: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:15: warning: const is taken away here from what 'fp_PtrsC' returns, which isn't declared to b{{.*}}
	//@ W i28-structured-binding-pointer
	void i28() { auto [pc] = SP{(fg_Nop(), &mp_pCur)}; *const_cast<CEntry **>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:30: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:54: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:41: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:30: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:54: warning: const is taken away here from what 'pc' points to, which it may have been given {{.*}}
	//@ W i29-reference-member
	void i29() { SR s{(fg_Nop(), mp_pCur)}; const_cast<CEntry *&>(s.m_r) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:42: warning: const is taken away here from what 'm_r' refers to, which it may have been given{{.*}}
	//@ W i30-reference-member-binding
	void i30() { SR s{(fg_Nop(), mp_pCur)}; auto &[r] = s; const_cast<CEntry *&>(r) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:57: warning: const is taken away here from what 'r' refers to, which it may have been given a{{.*}}
	//@ W i31-pointer-member
	void i31() { SP s{(fg_Nop(), &mp_pCur)}; *const_cast<CEntry **>(s.m_pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:20: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:31: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:20: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:44: warning: const is taken away here from what 'm_pc' points to, which it may have been give{{.*}}
	//@ W i32-array-element
	void i32() { CEntry *const *apc[1] = {(fg_Nop(), &mp_pCur)}; *const_cast<CEntry **>(apc[0]) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:64: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:51: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:40: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:64: warning: const is taken away here from what 'apc' points to, which it may have been given{{.*}}
	//@ W i33-const-local
	void i33() { CEntry *const *const pc = (fg_Nop(), &mp_pCur); *const_cast<CEntry **>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:41: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:64: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:52: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:41: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:64: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i34-lambda-copy-capture
	void i34() { CEntry *const *pc = (fg_Nop(), &mp_pCur); [pc] { *const_cast<CEntry **>(pc) = &g_Foreign; }(); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:65: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:65: warning: const is taken away here from what 'pc' points to, which it may have been given {{.*}}
	//@ W i35-reference-parameter-callee
	void fp_WriteRef(CEntry *const &_r) { const_cast<CEntry *&>(_r) = &g_Foreign; }
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-1]]:40: warning: const is taken away here from what '_r' refers to, which its callers may give as{{.*}}
	void i35() { fp_WriteRef((fg_Nop(), mp_pCur)); }
	//@ W i36-reference-parameter-direct
	void i36() { fp_WriteRef(mp_pCur); }
	//@ W i37-collection-reference-member
	void i37() { SRC s{(fg_Nop(), mp_Ptrs)}; const_cast<TPC &>(s.m_r).f_Insert(&g_Foreign); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:43: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:22: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:43: warning: const is taken away here from what 'm_r' refers to, which it may have been given{{.*}}
	//@ W i38-collection-pointer-member
	void i38() { SPC s{(fg_Nop(), &mp_Ptrs)}; const_cast<TPC *>(s.m_pc)->f_Insert(&g_Foreign); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:44: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:32: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:44: warning: const is taken away here from what 'm_pc' points to, which it may have been give{{.*}}
	//@ W i39-collection-reference-param-callee
	void fp_InsertRef(TPC const &_r) { const_cast<TPC &>(_r).f_Insert(&g_Foreign); }
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-1]]:37: warning: const is taken away here from what '_r' refers to, which its callers may give as{{.*}}
	void i39() { fp_InsertRef((fg_Nop(), mp_Ptrs)); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:28: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:29: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:28: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
	//@ W i40-opaque-unconst
	void i40() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *fg_OpaqueUnconst(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i41-opaque-unconst-direct
	void i41() { *fg_OpaqueUnconst(&mp_pCur) = &g_Foreign; }
	//@ W i42-opaque-unconst-ref
	void i42() { fg_OpaqueUnconstRef((fg_Nop(), mp_pCur)) = &g_Foreign; }
	//@ W i43-opaque-unconst-collection
	void i43() { TIC const *pc = (fg_Nop(), &mp_Free); fg_OpaqueUnconstTIC(pc)->f_InsertLast(&g_Foreign); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:31: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:42: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:31: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
	//@ W i44-visible-inline-helper
	void i44() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *fg_VisibleUnconst(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i45-volatile-target
	void i45() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<CEntry *volatile *>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i46-const-pointee-target
	void i46() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *const_cast<CEntry const **>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-3]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-6]]:58: warning: const is added here below a level that isn't const, through which a pointer to c{{.*}}
	//@ W i47-const-pointee-target-direct
	void i47() { CEntry *const *pc = &mp_pCur; *const_cast<CEntry const **>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:46: warning: const is added here below a level that isn't const, through which a pointer to c{{.*}}
	//@ W i48-volatile-direct
	void i48() { CEntry *const *pc = &mp_pCur; *const_cast<CEntry *volatile *>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i49-this-actor-store
	void i49() const { const_cast<CApp *>(this)->mp_pCur = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:21: warning: const is taken away here from the object 'i49' is called on, which its callers m{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i50-this-ref-store
	void i50() const { const_cast<CApp &>(*this).mp_pCur = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:21: warning: const is taken away here from the object 'i50' is called on, which its callers m{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:57: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i51-this-actor-insert
	void i51() const { const_cast<CApp *>(this)->mp_Ptrs.f_Insert(&g_Foreign); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:64: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:64: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given to it her{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:21: warning: const is taken away here from the object 'i51' is called on, which its callers m{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:64: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but wha{{.*}}
	//@ W i52-this-lambda
	void i52() const { [this] { const_cast<CApp *>(this)->mp_pCur = &g_Foreign; }(); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:66: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:66: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:30: warning: const is taken away here from the object 'i52' is called on, which its callers m{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:66: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i53-explicit-object
	void i53(this CApp const &_Self) { const_cast<CApp &>(_Self).mp_pCur = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:73: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:73: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:37: warning: const is taken away here from what '_Self' refers to, which its callers may give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:73: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i54-this-collection-cast
	void i54() const { const_cast<TPC *>(&mp_Ptrs)->f_Insert(&g_Foreign); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:39: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:21: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:21: warning: const is taken away here from the object 'i54' is called on, which its callers m{{.*}}
	//@ W i55-this-kept-pointer
	void i55() const { CApp *pThis = const_cast<CApp *>(this); pThis->mp_pCur = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: const is taken away here from the object 'i55' is called on, which its callers m{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:78: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i56-this-kept-slot
	void i56() const { CEntry **p = &const_cast<CApp *>(this)->mp_pCur; *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:34: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: const is taken away here from the object 'i56' is called on, which its callers m{{.*}}
	//@ W i57-folded-conditional-ref-collection
	void i57() { TPC const &r = fg_B() ? mp_Ptrs : mp_OtherPtrs; const_cast<TPC &>(r).f_Insert(&g_Foreign); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:63: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is changed or given her{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:63: warning: 'mp_Ptrs' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but is {{.*}}
	//@ W i58-cstyle-ref
	void i58() { CEntry *const &r = (fg_Nop(), mp_pCur); (CEntry *&)r = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:70: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what is given to i{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:70: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i59-functional-cast
	void i59() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *TPP(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:58: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i60-cast-in-condition
	void i60() { CEntry *const *pc = (fg_Nop(), &mp_pCur); if (CEntry **p = const_cast<CEntry **>(pc)) *p = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:74: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:74: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i61-cast-in-return
	CEntry **fp_Ret() { CEntry *const *pc = (fg_Nop(), &mp_pCur); return const_cast<CEntry **>(pc); }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:71: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:53: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:42: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:71: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ W i62-intrusive-slot-reference-local
	void i62() { CEntry *const &r = (fg_Nop(), std::as_const(mp_Free).f_FirstSlot()); const_cast<CEntry *&>(r) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:84: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:84: warning: const is taken away here from what 'f_FirstSlot' returns, which isn't declared t{{.*}}
	//@ W i63-intrusive-slot-pointer-local
	void i63() { CEntry *const *pc = std::as_const(mp_Free).f_FirstSlotPointer(); *const_cast<CEntry **>(pc) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:81: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-2]]:81: warning: const is taken away here from what 'f_FirstSlotPointer' returns, which isn't dec{{.*}}
	//@ W i64-pointer-to-member
	void i64() { CEntry *const CApp::*pm = &CApp::mp_pCur; this->*const_cast<CEntry *CApp::*>(pm) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:42: warning: a pointer to 'mp_pCur', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), is take{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:42: warning: a pointer to 'mp_pCur', a member declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), is take{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:42: warning: a pointer to 'mp_pCur', a member declared to hold entries of 'mp_Pool' (DMibActo{{.*}}
	//@ W i65-launder
	void i65() { CEntry *const *pc = (fg_Nop(), &mp_pCur); *std::launder(const_cast<CEntry **>(pc)) = &g_Foreign; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-NEW: :[[@LINE-2]]:71: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-3]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-4]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-5]]:71: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ C c01-void-roundtrip-unannotated
	void c01() { void const *pv = &mp_pOther; *static_cast<CEntry **>(const_cast<void *>(pv)) = &g_Foreign; }
	//@ C c02-const-only
	void c02() { CEntry *const *pc = (fg_Nop(), &mp_pCur); mp_pOther = *pc; }
// CHECK-MESSAGES-NEW: :[[@LINE-1]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-OLD: :[[@LINE-2]]:46: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but is changed or give{{.*}}
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-3]]:35: warning: 'mp_pCur' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), bu{{.*}}
	//@ C c03-this-unannotated
	void c03() const { const_cast<CApp *>(this)->mp_pOther = &g_Foreign; }
// CHECK-MESSAGES-BOTH-DAG: :[[@LINE-1]]:21: warning: const is taken away here from the object 'c03' is called on, which its callers m{{.*}}
};
