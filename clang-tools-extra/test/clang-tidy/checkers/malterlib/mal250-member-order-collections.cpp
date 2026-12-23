// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The order of a class's members (7.5.4) with collections: an element that is copied out of one isn't a view of it, and what an
// intrusive list links doesn't end with it (DMibReturnsReachable()).
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#define K DMibKeepsArgument
#define KC [[clang::annotate("malterlib-keeps-copy-of-argument")]]
struct CSt9 { CSt9(); CSt9(CSt9 const &); CSt9 &operator = (CSt9 const &); ~CSt9(); char *m_p; };
struct CFile { CSt9 m_S; int m_Flags = 0; CSt9 m_T; };
template <typename T> struct TMp { TMp(); TMp(TMp const &); ~TMp(); TMp &operator = (TMp const &); struct CIt { T *m_p; DMibReturnsPart() T &operator * () const; DMibReturnsPart() T *operator -> () const; CIt &operator ++ (); explicit operator bool () const; }; DMibReturnsPart() CIt f_GetIterator(); DMibReturnsPart() T &operator [] (int _i); DMibReturnsPart() T *f_FindEqual(int _i); void f_Clear(); DMibOwnedPart T *m_p; };
struct CState { TMp<CFile> m_Files; CSt9 m_N; };
struct CGen { CState m_G; CState m_B; void f0(); };
struct CLink { void *m_p; }; struct CChunk { CLink m_L; int m_n; };
template <typename T> struct TLi { TLi(); ~TLi(); DMibReturnsPart() T *f_GetFirst(); void f_Insert(K T *_p); void f_InsertU(T *_p); DMibReturnsPart() T *f_Pop(); T *m_p; };
void a1() { CGen S; for (auto i = S.m_B.m_Files.f_GetIterator(); i; ++i) { auto &F = S.m_G.m_Files[1]; F = *i; } } // C
void a2() { CGen S; S.m_B = S.m_G; for (auto i = S.m_B.m_Files.f_GetIterator(); i; ++i) { auto &F = S.m_G.m_Files[1]; F = *i; F.m_Flags |= 1; } } // C
void a3() { CGen S; S.m_G.m_Files[1] = S.m_B.m_Files[1]; } // C
void CGen::f0() { m_G.m_Files[1] = m_B.m_Files[1]; } // C
struct P1 { TLi<CChunk> m_F; TLi<CChunk> m_E; void f() { CChunk *p = m_F.f_GetFirst(); if (!p) p = m_E.f_GetFirst(); m_F.f_Insert(p); } }; // C
struct P2 { TLi<CChunk> m_F; TLi<CChunk> m_E; void f() { m_F.f_Insert(m_E.f_Pop()); } }; // C
struct CBl { CChunk *m_pC; int m_n; }; template <typename T> struct TLr { TLr(); ~TLr(); DMibReturnsReachable() T *f_GetFirst(); void f_Insert(T *_p); T *f_Pop(); T *m_p; };
struct CCh { TLr<CBl> m_Fr; int m_n; }; struct CBk { CCh *m_pC; }; struct CC2 { TLr<CBk> m_Fr; int m_n; }; struct CBk2 { CC2 *m_pC; }; struct CC3 { TLr<CBk2> m_Fr; int m_n; }; struct CBx { struct CCx *m_pC; }; struct CCx { TLr<CBx> m_Fr; int m_n; };
struct P3 { TLr<CCx> m_F; TLr<CCx> m_E; void f() { CCx *p = m_F.f_GetFirst(); CBx *b = nullptr; if (p) b = p->m_Fr.f_Pop(); else { p = m_E.f_GetFirst(); if (p) b = p->m_Fr.f_Pop(); } if (b) b->m_pC = p; } }; // C
struct P4 { TLr<CCx> m_F; TLr<CCx> m_E; void f() { CBx *b = m_F.f_GetFirst()->m_Fr.f_Pop(); b->m_pC = m_E.f_GetFirst(); } }; // C reachable, not a part
struct P5 { TLr<CCx> m_F; CCx m_C; void f() { m_F.f_GetFirst()->m_Fr.f_GetFirst()->m_pC = &m_C; } }; // ? put in what the list only reaches
struct CEn2 { CFile const *m_p = nullptr; int m_n; ~CEn2(); }; struct CNd { TMp<CNd> *m_pParent; int m_n; ~CNd(); }; void fg_Use2(CFile const *_p);
struct Q1 { CEn2 m_E; CFile m_D; void f() { TMp<CEn2> L; L[0].m_p = &m_D; m_E = L[0]; } }; // ? known miss: what is stored into an element isn't in what an accessor gives
struct Q2 { CNd m_E; TMp<CNd> m_D; void f() { for (auto i = m_D.f_GetIterator(); i; ++i) m_E = *i; } }; // W an element that can point to its map
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct Q3 { TMp<CFile> m_A; TMp<CFile> m_B; void f() { for (auto i = m_B.f_GetIterator(); i; ++i) m_A[0] = *i; } }; // C
struct CItH { TMp<CFile>::CIt m_i; ~CItH(); }; struct Q4 { CItH m_E; TMp<CFile> m_D; void f() { auto i = m_D.f_GetIterator(); m_E.m_i = i; } }; // W the iterator itself is kept
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct CLk { CLk *m_pNext = nullptr; }; template <typename T> struct TIn { TIn(); ~TIn(); DMibReturnsReachable() T *f_GetFirst(); DMibReturnsReachable() T &f_First(); void f_Insert(T *_p); CLk m_Head; };
struct CIt9 { CLk m_L; int m_n; }; struct CKe { CIt9 *m_p = nullptr; ~CKe(); void f_Set(K CIt9 *_p); }; struct CKl { TIn<CIt9> *m_p = nullptr; ~CKl(); };
struct R1 { CKe m_E; TIn<CIt9> m_L; void f() { m_E.m_p = m_L.f_GetFirst(); } }; // C the element is elsewhere
struct R2 { CKe m_E; TIn<CIt9> m_L; void f() { CIt9 *p = m_L.f_GetFirst(); if (p) m_E.f_Set(p); } }; // C
struct R3 { CKe m_E; TIn<CIt9> m_L; void f() { m_E.m_p = &m_L.f_First(); } }; // C
struct R4 { CKl m_E; TIn<CIt9> m_L; void f() { m_E.m_p = &m_L; } }; // W the list itself
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_L' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct R5 { CKe m_E; TMp<CIt9> m_L; void f() { m_E.m_p = m_L.f_FindEqual(1); } }; // W an element of a map
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_L' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct R6 { CKe m_E; TLi<CIt9> m_L; void f() { m_E.m_p = m_L.f_GetFirst(); } }; // W a list with a pointer to its elements
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_L' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
struct R7 { CKe m_E; CIt9 m_D; void f() { m_E.m_p = &m_D; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_D' ends before 'm_E' when their object is destroyed, since it is made after it,{{.*}}
template <typename k, typename v> struct TM2 { TM2(); ~TM2(); DMibReturnsPart() v &operator [] (k const &_k); DMibOwnedPart v *m_p; k *m_pK; }; using NMib::NContainer::TCMap;
struct CPl2 { CFile const *m_p = nullptr; }; struct CHv { CPl2 m_P; ~CHv(); };
struct S1 { TCMap<CSt9, CFile *> m_I; CFile m_D; void f(CSt9 const &_k) { m_I[_k] = &m_D; } }; // C an index of raw pointers, whatever the end of its keys does
struct S2 { TCMap<CSt9, CEn2> m_I; CFile m_D; void f(CSt9 const &_k) { m_I[_k].m_p = &m_D; } }; // W the value's end reads it
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'm_D' ends before 'm_I' when their object is destroyed, since it is made after it,{{.*}}
struct S3 { TCMap<CSt9, CEn2> m_I; CFile m_D; void f(CSt9 const &_k) { CEn2 E; E.m_p = &m_D; m_I[_k] = E; } }; // ? known miss: what a local whose class writes a destructor holds isn't followed when it is copied
struct S4 { TCMap<CSt9, CHv> m_I; CFile m_D; void f(CSt9 const &_k) { CPl2 E; E.m_p = &m_D; m_I[_k].m_P = E; } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 'm_D' ends before 'm_I' when their object is destroyed, since it is made after it,{{.*}}

