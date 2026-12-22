// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A temporary HANDLE (a second owner of a state that others own too) given to a parameter declared DMibKeepsArgument is reported
// as any temporary is: the declaration says that the argument, or a part of it, is kept (7.2.3, 7.4.2, R224). Whether the state
// lives on with another owner isn't asked. Of the accessors of a temporary (p01 on), what the class can have or own is reported.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
inline int g_n;
struct CActorHolder { int m_n = 0; }; struct CBase { }; struct CMine : CBase { };
template <typename T> struct TCHandle
{
	TCHandle(); ~TCHandle(); TCHandle(DMibSharesStateWithArgument TCHandle const &_o); TCHandle(DMibKeepsArgument TCHandle &&_o); template <typename O> TCHandle(DMibSharesStateWithArgument TCHandle<O> const &_o);
	TCHandle &operator = (DMibSharesStateWithArgument TCHandle const &_o); TCHandle &operator = (DMibKeepsArgument TCHandle &&_o); DMibReturnsPart() CActorHolder *f_Get() const; void f_Clear(); CActorHolder *m_p;
};
struct CGlobalLike { CActorHolder *m_p; }; void fg_Run(); bool fg_B();
struct CScope { CScope(CGlobalLike &_TL, DMibKeepsArgument TCHandle<CBase> const &_a); ~CScope(); CGlobalLike &m_TL; CActorHolder *m_pLast; };
struct CWith { CWith(DMibKeepsArgument TCHandle<CBase> const &_a); TCHandle<CBase> const &m_A; void f_Run() const; };
template <typename T> TCHandle<T> fg_New(); template <typename T> TCHandle<T> fg_This(DMibSharesStateWithArgument T const *_pThis); TCHandle<CMine> &fg_Ref(); inline TCHandle<CMine> g_A; inline CActorHolder *g_pH;
void a01(CGlobalLike &_TL, TCHandle<CMine> const &_A) { TCHandle<CMine> Mine = _A; CScope S(_TL, Mine); fg_Run(); } // W converted: Mine holds it on (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void a02(CGlobalLike &_TL) { CScope S(_TL, fg_New<CBase>()); fg_Run(); } // W new, dies
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
using umint = decltype(sizeof(0)); template <typename T> struct TCUniquePointer { T *m_p; TCUniquePointer(); TCUniquePointer(T *_p); TCUniquePointer(TCUniquePointer &&); ~TCUniquePointer(); T &operator * () const; DMibReturnsPart() T *operator -> () const; }; using HB = TCHandle<CBase>; using HM = TCHandle<CMine>; inline HB g_B; CMine *fg_Find2();
#define KP(N) N(DMibKeepsArgument HB const &_a); ~N(); void f_Do();
struct K01 { KP(K01) HB const *m_p; }; struct K02B { HB const &m_A; K02B(HB const &); }; struct K02 : K02B { KP(K02) }; struct K03I { HB const *m_p; }; struct K03 { KP(K03) K03I m_I; }; struct K04 { KP(K04) K03I m_a[2]; }; struct K05 { KP(K05) TCUniquePointer<K03I> m_p; }; struct K06 { KP(K06) K03I *m_pI; }; struct K07 { KP(K07) unsigned char m_a[32]; }; struct K08 { KP(K08) void *m_p; }; struct K09 { KP(K09) NMib::NFunction::TCFunction<void ()> m_f; }; struct K10 { KP(K10) NMib::NContainer::TCVector<HB const *> m_v; }; struct K11 { KP(K11) HB const **m_pp; }; struct K12 { KP(K12) CActorHolder *const *m_pp; }; struct K13 { KP(K13) CActorHolder *const &m_r; }; struct K14 { KP(K14) __UINTPTR_TYPE__ m_n; }; struct K15U; struct K15 { KP(K15) K15U *m_p; }; struct K16 { KP(K16) TCUniquePointer<K15U> m_p; }; struct K17 { KP(K17) union { HB const *m_p; int m_n; }; }; struct K18 { KP(K18) int m_a[8]; }; struct K19 { KP(K19) NMib::NContainer::TCVector<K03I> m_v; }; struct K20 { KP(K20) NMib::NStorage::TCSharedPointer<K03I> m_p; }; template <typename F> struct K21T { F m_f; }; struct K22 { KP(K22) CActorHolder *m_p; }; struct K23Ab { virtual void f() = 0; virtual ~K23Ab(); }; struct K23 { KP(K23) TCUniquePointer<K23Ab> m_p; }; struct K24 { KP(K24) K23Ab *m_p; }; struct K25 { KP(K25) alignas(8) char m_a[8]; int m_n; }; struct K26 { KP(K26) TCUniquePointer<unsigned char> m_p; }; struct K27 { KP(K27) HB const *&m_r; }; struct K28 { KP(K28) K28 *m_pNext; HB const *m_pA; }; struct K29 { KP(K29) TCUniquePointer<K29> m_pNext; int m_n; }; struct K30 { KP(K30) HM const *m_p; }; struct K31 { KP(K31) void (*m_pf)(HB const &); }; struct K32 { KP(K32) CActorHolder *HB::*m_pm; }; struct K33V : virtual K02B { K33V(); }; struct K33 { KP(K33) K33V m_v; }; struct K34 { K34(DMibKeepsArgument HB const &_a); void f_Set(DMibKeepsArgument HB const &_a); CActorHolder *m_p; }; struct K35 { K35(); ~K35(); void f_Set(DMibKeepsArgument HB const &_a); K03I m_I; };
// CHECK-MESSAGES: :[[@LINE-1]]:853: warning: 'm_p' holds a pointer to const in a union with 'm_n', through which it is read back without const; take the union apart, or give both members the same{{.*}}
struct KNode { HB const &m_A; int m_n; }; KNode *fg_MkNode(DMibReturnsPart() HB const &_a); KNode &fg_MkNodeR(DMibReturnsPart() HB const &_a); KNode fg_MkNodeV(DMibReturnsPart() HB const &_a); struct KH2 { CActorHolder *m_p; }; KH2 *fg_MkH2(DMibReturnsPart() HB const &_a); KH2 fg_MkH2V(DMibReturnsPart() HB const &_a); inline KNode *g_pNode; inline KH2 g_H2; template <typename F> K21T<F> fg_K21(F _f);
template <typename T> struct TCWeakH { TCWeakH(); ~TCWeakH(); TCWeakH(DMibSharesStateWithArgument TCHandle<T> const &_o); CActorHolder *m_p; }; template <typename T> struct TCStrong { TCStrong(); ~TCStrong(); TCStrong(TCStrong const &); TCStrong(DMibSharesStateWithArgument TCWeakH<T> const &_o); DMibReturnsPart() CActorHolder *f_Get() const; CActorHolder *m_p; }; struct KS { KS(DMibKeepsArgument TCStrong<CBase> const &_a); ~KS(); CActorHolder *m_p; }; inline TCWeakH<CBase> g_W; TCWeakH<CBase> fg_Weak();
void fg_Swap(HM &_a, HM &_b); void fg_Chg(HM &_a); void fg_ChgP(HM *_p); void fg_Reg(DMibKeepsArgument HM &_a); struct CHr { HM *m_p; void f_Go(); }; void fg_ChH(CHr _h); void fg_Get(HM &&_a);
void m01(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K01 k(Mine); k.f_Do(); } // W holds it K01
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m02(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K02 k(Mine); k.f_Do(); } // W holds it K02
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m03(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K03 k(Mine); k.f_Do(); } // W holds it K03
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m04(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K04 k(Mine); k.f_Do(); } // W holds it K04
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m05(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K05 k(Mine); k.f_Do(); } // W holds it K05
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m06(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K06 k(Mine); k.f_Do(); } // W a pointer to what can K06
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m07(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K07 k(Mine); k.f_Do(); } // W holds it K07
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m08(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K08 k(Mine); k.f_Do(); } // W holds it K08
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m09(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K09 k(Mine); k.f_Do(); } // W holds it K09
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m10(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K10 k(Mine); k.f_Do(); } // W holds it K10
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m11(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K11 k(Mine); k.f_Do(); } // W holds it K11
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m12(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K12 k(Mine); k.f_Do(); } // W holds it K12
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m13(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K13 k(Mine); k.f_Do(); } // W holds it K13
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m14(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K14 k(Mine); k.f_Do(); } // W an integer K14
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m15(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K15 k(Mine); k.f_Do(); } // W holds it K15
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m16(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K16 k(Mine); k.f_Do(); } // W holds it K16
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m17(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K17 k(Mine); k.f_Do(); } // W holds it K17
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m18(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K18 k(Mine); k.f_Do(); } // W ints K18
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m19(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K19 k(Mine); k.f_Do(); } // W holds it K19
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m20(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K20 k(Mine); k.f_Do(); } // W holds it K20
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m21(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K22 k(Mine); k.f_Do(); } // W only the holder K22 (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m22(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K23 k(Mine); k.f_Do(); } // W holds it K23
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m23(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K24 k(Mine); k.f_Do(); } // W an interface pointed to K24
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m24(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K25 k(Mine); k.f_Do(); } // W holds it K25
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m25(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K26 k(Mine); k.f_Do(); } // W holds it K26
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m26(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K27 k(Mine); k.f_Do(); } // W holds it K27
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m27(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K28 k(Mine); k.f_Do(); } // W holds it K28
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m28(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K29 k(Mine); k.f_Do(); } // W a list of itself K29 (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m29(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K30 k(Mine); k.f_Do(); } // W another handle type K30
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m30(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K31 k(Mine); k.f_Do(); } // W a function pointer K31 (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m31(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K32 k(Mine); k.f_Do(); } // W a member pointer K32 (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m32(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K33 k(Mine); k.f_Do(); } // W holds it K33
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m33(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K34 k(Mine); fg_Run(); } // W (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m34(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { K34 k(g_B); { HM Mine = g_A; k.f_Set(Mine); } fg_Run(); } // W Mine ends first
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m35(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { K34 k(g_B); k.f_Set(g_A); fg_Run(); } // W a global (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m36(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; K35 k; k.f_Set(Mine); fg_Run(); } // W a function keeps the handle
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m37(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; g_pNode = fg_MkNode(Mine); } // W a node with a reference
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void m38(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; KNode *p = fg_MkNode(Mine); g_pH = p->m_A.f_Get(); } // W a node, a local
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void m39(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; KNode &p = fg_MkNodeR(Mine); g_pH = p.m_A.f_Get(); } // W by reference
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void m40(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; KNode p = fg_MkNodeV(Mine); g_pH = p.m_A.f_Get(); } // W by value
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:103: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void m41(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; KH2 *p = fg_MkH2(Mine); g_pH = p->m_p; } // W the state only (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void m42(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; KH2 p = fg_MkH2V(Mine); p.m_p->m_n = 1; } // W by value (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void m43(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { KS k(g_W); fg_Run(); } // W a weak source keeps nothing alive
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m44(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { TCWeakH<CBase> w = fg_Weak(); KS k(w); fg_Run(); } // W a weak local
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m45(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { TCWeakH<CBase> w = fg_Weak(); CActorHolder *p = TCStrong<CBase>(w).f_Get(); p->m_n = 1; } // W a pointer by a weak local
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void m46(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HB b = g_B; TCWeakH<CBase> w(b); KS k(w); fg_Run(); } // W weak of a strong local (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'k', which can be read after that; keep it only in w{{.*}}
void m47(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { KS k(TCWeakH<CBase>(g_B)); fg_Run(); } // C weak of a global
void m48(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, g_A); g_A = fg_New<CMine>(); fg_Run(); } // W a global given another value
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m49(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, g_A); fg_Chg(g_A); fg_Run(); } // W a global changed
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m50(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, g_A); fg_Run(); } // W a global (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m51(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; HM &m = Mine; CScope S(_TL, Mine); m = fg_New<CMine>(); fg_Run(); } // W changed by a name
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m52(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; HM *p = &Mine; CScope S(_TL, Mine); *p = fg_New<CMine>(); fg_Run(); } // W changed by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m53(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; HM *p = &Mine; CScope S(_TL, Mine); p->f_Clear(); fg_Run(); } // W cleared by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m54(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; CScope S(_TL, Mine); [&] { Mine = fg_New<CMine>(); }(); fg_Run(); } // W by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m55(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; auto l = [&] { Mine.f_Clear(); }; CScope S(_TL, Mine); l(); fg_Run(); } // W by a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m56(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; fg_Reg(Mine); CScope S(_TL, Mine); fg_Run(); } // W kept, then any call
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'Mine' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep the{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:96: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m57(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; CScope S(_TL, Mine); fg_Chg(Mine); fg_Run(); } // W given changeably
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m58(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; CScope S(_TL, Mine); fg_ChgP(&Mine); fg_Run(); } // W given by address
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m59(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; CScope S(_TL, Mine); fg_ChH(CHr{&Mine}); fg_Run(); } // W by a holder by value
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m60(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; CHr h{&Mine}; CScope S(_TL, Mine); h.f_Go(); fg_Run(); } // W by a named holder
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m61(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A, O; CScope S(_TL, Mine); fg_Swap(Mine, O); fg_Run(); } // W swapped
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m62(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; CScope S(_TL, Mine); fg_Get(static_cast<HM &&>(Mine)); fg_Run(); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m63(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM a[2]; CScope S(_TL, a[0]); a[1].f_Clear(); fg_Run(); } // W another element (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m64(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM a[2]; int i = fg_B(); CScope S(_TL, a[0]); a[i].f_Clear(); fg_Run(); } // W an element
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m65(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { struct { HM m; } s; CScope S(_TL, s.m); s.m.f_Clear(); fg_Run(); } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m66(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { struct { HM m; } s; CScope S(_TL, s.m); s = {}; fg_Run(); } // W the whole
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m67(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; { CScope S(_TL, Mine); } Mine.f_Clear(); } // W after (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m68(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; for (;;) { CScope S(_TL, Mine); if (fg_B()) break; Mine.f_Clear(); fg_Run(); } } // W in a loop
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m69(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; for (int i = 0; i < 2; ++i) { Mine.f_Clear(); CScope S(_TL, Mine); fg_Run(); } } // W before each (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m70(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM Mine = g_A; HM const &c = Mine; CScope S(_TL, c); Mine.f_Clear(); fg_Run(); } // W named const, changed
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m71(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, fg_Ref()); fg_Run(); } // W what an undeclared call gives
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m72(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, fg_B() ? HM(g_A) : fg_New<CMine>()); fg_Run(); } // W one of two
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m73(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { static HM s_A; CScope S(_TL, s_A); fg_Run(); } // W a static (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m74(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { thread_local HM s_A; CScope S(_TL, s_A); fg_Run(); } // W thread local (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m75(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM *p = new HM; CScope S(_TL, *p); fg_Run(); delete p; } // W the heap
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m76(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { HM *p = new HM; CScope S(_TL, *p); delete p; fg_Run(); } // W the heap, ended
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m77(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, *_p); fg_Run(); } // W a pointer parameter (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m78(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, *_p); _p->f_Clear(); fg_Run(); } // W a pointer parameter, cleared
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m79(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, _r); _r = fg_New<CMine>(); fg_Run(); } // W a reference parameter, given another
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m80(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, _v); fg_Run(); } // W a value parameter (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m81(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { CScope S(_TL, _v); _v.f_Clear(); fg_Run(); } // W a value parameter cleared
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m82(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { try { HM Mine = g_A; CScope S(_TL, Mine); fg_Run(); Mine.f_Clear(); } catch (...) { } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m83(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { auto l = [&] { CScope S(_TL, _r); fg_Run(); }; l(); } // W in a closure (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m84(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { auto l = [m = HM(g_A)](CGlobalLike &_t) { CScope S(_t, m); fg_Run(); }; l(_TL); } // W an init capture (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
void m85(CGlobalLike &_TL, HM *_p, HM &_r, HM _v) { auto l = [m = HM(g_A)](CGlobalLike &_t) mutable { CScope S(_t, m); m.f_Clear(); fg_Run(); }; l(_TL); } // W an init capture cleared
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
struct CMe : CMine { HM m_A; CGlobalLike m_TL; void n01() { CScope S(m_TL, m_A); m_A = fg_New<CMine>(); fg_Run(); } // W a member given another value
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
	void n02() { CScope S(m_TL, m_A); m_A.f_Clear(); fg_Run(); } // W a member cleared
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
	void n03() { CScope S(m_TL, m_A); f_Un(); } // W a member, an unknown function of its own (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
	void f_Un(); void n04() { CScope S(m_TL, m_A); fg_Run(); } // W (reported, R224)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'S', which can be read after that; keep it only in w{{.*}}
};
struct CIf1 { virtual void f() = 0; virtual ~CIf1(); }; struct CIf2 { virtual void g() = 0; virtual ~CIf2(); int m_n; }; struct CBoth : CIf1, CIf2 { }; struct COwnI { TCUniquePointer<CIf1> m_p; DMibReturnsPart() CIf2 &f_As() const; DMibReturnsPart() CIf2 *f_AsP() const; ~COwnI(); }; COwnI fg_OwnI(); struct CTx { int m_n; ~CTx(); }; struct CInts { alignas(8) int m_a[8]; ~CInts(); DMibReturnsPart() CTx &f_T() const; }; CInts fg_Ints(); struct CNum2 { __UINTPTR_TYPE__ m_n; ~CNum2(); DMibReturnsPart() CTx &f_T() const; }; CNum2 fg_Num2(); struct CBufs { unsigned char m_a[8]; ~CBufs(); DMibReturnsPart() CTx &f_T() const; }; CBufs fg_Bufs(); struct CNoD { CTx *m_p; CNoD(CNoD const &); DMibReturnsPart() CTx &f_T() const; }; CNoD fg_NoD(); struct CNoP { NMib::NContainer::TCVector<TCUniquePointer<CTx>> m_v; DMibReturnsPart() CTx &f_T() const; }; CNoP fg_NoP(); struct COwnF { NMib::NFunction::TCFunction<int ()> m_f; ~COwnF(); DMibReturnsPart() CTx &f_T() const; }; COwnF fg_OwnF(); struct CLocV { int const *m_pI; ~CLocV(); DMibReturnsPart() CTx &f_T() const; }; CLocV fg_LocV(DMibReturnsPart() int const &_n); inline CTx *g_pTx; CTx &fg_TxOf(DMibReturnsPart() CLocV const &_v); struct CPolT { virtual ~CPolT(); DMibReturnsPart() CTx &f_T() const; }; CPolT fg_PolT(); struct CPimp { struct CI; CI *m_p; ~CPimp(); DMibReturnsPart() CTx &f_T() const; }; CPimp fg_Pimp(); struct CVal2 { CIf2 *m_p; }; CVal2 fg_Val2(DMibReturnsPart() CInts const &_i);
void p01() { CIf2 &r = fg_OwnI().f_As(); g_n = r.m_n; } // W another interface of what it owns
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void p02() { CIf2 *p = fg_OwnI().f_AsP(); g_n = p->m_n; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void p03() { CTx &r = fg_Ints().f_T(); g_n = r.m_n; } // W made in its ints
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void p04() { CTx &r = fg_Num2().f_T(); g_n = r.m_n; } // W an address held as a number
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void p05() { CTx &r = fg_Bufs().f_T(); g_n = r.m_n; } // W raw bytes
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void p06() { CTx &r = fg_NoD().f_T(); g_n = r.m_n; } // W a pointer, no written destructor, a member of that type
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void p07() { CTx &r = fg_NoP().f_T(); g_n = r.m_n; } // W owned by a container of owners
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void p08() { CTx &r = fg_OwnF().f_T(); g_n = r.m_n; } // W a function object can have it
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void p09() { int L = 0; g_pTx = &fg_LocV(L).f_T(); } // W it refers to a local
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void p10() { CTx &r = fg_PolT().f_T(); g_n = r.m_n; } // W a polymorphic class
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void p11() { CTx &r = fg_Pimp().f_T(); g_n = r.m_n; } // W pimpl
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
CVal2 p12() { return fg_Val2(fg_Ints()); } // C by value
CTx &p13() { return fg_Ints().f_T(); } // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
void p14() { auto l = []() -> CTx & { return fg_Bufs().f_T(); }; g_n = l().m_n; } // W by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
