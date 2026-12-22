// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// The same as the framework writes it: checks put into a list by a closure and run at the end, functions run for each element of a
// list, an actor's functions in a list. What the runner does with the list is told by its declaration only. W is a defect, C is right;
// "known" marks a line whose report differs from that.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
using namespace NMib::NConcurrency;
#ifndef DMibRunsToCompletion
#define DMibRunsToCompletion [[clang::annotate("malterlib-runs-to-completion")]]
#endif
#ifndef DMibRunsGivenFunctionBeforeCompletion
#define DMibRunsGivenFunctionBeforeCompletion [[clang::annotate("malterlib-runs-given-function-before-completion")]]
#endif
#define KA DMibKeepsArgument
#define KC DMibKeepsCopyOfArgument
#define RP DMibReturnsPart()
struct CS { CS(); CS(CS const &); CS &operator = (CS const &); ~CS(); void f_Set(int _n); int f_Get() const; int m_n; RP CS &f_Me(); };
// a function object as the framework's: undeclared (FU) and declared (FK)
template <typename T> struct TFU; template <typename R, typename ...P> struct TFU<R (P...)> { TFU(); ~TFU(); TFU(TFU const &) = default; TFU(TFU &&) = default; TFU &operator = (TFU const &) = default; TFU &operator = (TFU &&) = default; template <typename F> requires (!__is_same(__remove_cvref(F), TFU)) TFU(F &&_f) { mp_p = new auto(_f); } template <typename F> requires (!__is_same(__remove_cvref(F), TFU)) TFU &operator = (F &&_f) { mp_p = new auto(_f); return *this; } R operator () (P...) const; void *mp_p = nullptr; };
template <typename T> struct TFK; template <typename R, typename ...P> struct TFK<R (P...)> { TFK(); ~TFK(); TFK(KC TFK const &); TFK(KC TFK &&); TFK &operator = (KC TFK const &); TFK &operator = (KC TFK &&); template <typename F> requires (!__is_same(__remove_cvref(F), TFK)) TFK(KA F &&_f) { mp_p = new auto(_f); } template <typename F> requires (!__is_same(__remove_cvref(F), TFK)) TFK &operator = (KA F &&_f) { mp_p = new auto(_f); return *this; } R operator () (P...) const; void *mp_p = nullptr; };
template <typename T> struct TVU { TVU(); ~TVU(); T &f_Insert(); T &f_Insert(T const &_v); T &f_Insert(T &&_v); T &operator [] (int _i); T *begin(); T *end(); void f_Clear(); T *m_p; };
template <typename T> struct TVK { TVK(); ~TVK(); RP T &f_Insert(); RP T &f_Insert(KC T const &_v); RP T &f_Insert(KC T &&_v); RP T &operator [] (int _i); RP T *begin(); RP T *end(); void f_Clear(); T *m_p; };
template <typename T> struct TVP { TVP(); ~TVP(); RP T &f_Insert(); RP T &f_Insert(T const &_v); RP T &f_Insert(KA T &&_v); RP T &operator [] (int _i); RP T *begin(); RP T *end(); void f_Clear(); T *m_p; };
template <typename T> using TFP = NMib::NFunction::TCFunction<T>; template <typename T> using TFQ = TFU<T>; template <typename T> using TVQ = TVP<T>;
template <typename T> struct TMK { TMK(); ~TMK(); RP T &operator [] (int _i); T *m_p; };
struct CRule { int m_n; }; struct CBuild { int m_n = 0; CRule *m_pRule = nullptr; };
void fg_Run(DMibRunsGivenFunctionInPlace TFU<void ()> const &_f); template <typename F> void fg_InPl(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } bool fg_C();
struct CCat { template <typename F> void operator / (F &&_f) const; }; CCat fg_Cat(int); template <typename F> void fg_Und(F &&_f); template <typename F> void fg_Und(F &&_f) { _f(); } template <typename F> void CCat::operator / (F &&_f) const { _f(); } void fg_UndF(TFU<void ()> const &_f);
template <typename T> struct TAc { TAc(int); TAc(TAc const &); ~TAc(); T *operator -> () const; T *m_p; }; template <typename T> struct TAR { TAR(int); TAR(TAR const &); ~TAR(); RP T *operator -> () const; T *m_p; }; void fg_Chk(TAc<int> const &_p); struct CGl { template <typename F> void operator / (F &&_f) const; }; template <typename F> void CGl::operator / (F &&_f) const { static auto s = _f; s(); }
struct CDB { template <typename F> TCFuture<int> operator / (DMibRunsGivenFunctionBeforeCompletion F &&_f) const; }; template <typename F> TCFuture<int> CDB::operator / (F &&_f) const { _f(); return {
}; }
struct CDC { template <typename F> TCFuture<int> operator / (DMibRunsToCompletion F &&_f) const; }; template <typename F> TCFuture<int> CDC::operator / (F &&_f) const { _f(); return {
}; }
struct CDI { template <typename F> TCFuture<int> operator / (DMibRunsGivenFunctionInPlace F &&_f) const; }; template <typename F> TCFuture<int> CDI::operator / (F &&_f) const { _f(); return {
}; }
struct CDN { template <typename F> TCFuture<int> operator / ( F &&_f) const; }; template <typename F> TCFuture<int> CDN::operator / (F &&_f) const { _f(); return {
}; }
template <typename T> struct TMF { T *f_Find(int _n); RP T *f_FindR(int _n); T *m_p; }; struct COpts { bool f_On(int _n) const; int m_n; }; struct CInt { TMF<COpts *> m_By; };
template <typename C, typename F> TCFuture<int> fg_ParU(C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> DMibRunsToCompletion TCFuture<int> fg_ParC(C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> TCFuture<int> fg_ParP(DMibRunsGivenFunctionBeforeCompletion C &&_c, F &&_f, bool _b) { return {}; } template <typename C, typename F> TCFuture<int> fg_ParN(DMibNotGivenBack C &&_c, DMibRunsGivenFunctionBeforeCompletion F &&_f, bool _b) { return {}; } template <typename C, typename F> TCFuture<int> fg_ParI(DMibRunsGivenFunctionInPlace C &&_c, DMibRunsGivenFunctionInPlace F &&_f, bool _b) { return {
}; }
template <typename T> struct TLP { TLP(); ~TLP(); RP T &f_Insert(KA T &&_v); RP T &f_GetFirst(); void f_Remove(T &_v); bool f_IsEmpty() const; T *m_p; }; template <typename T> struct TVS { TVS(); ~TVS(); void f_SetLen(int _n); RP T *begin(); RP T *end(); T *m_p; }; struct CCatS { template <typename F> void operator % (F &&_f) const; }; template <typename F> void CCatS::operator % (F &&_f) const { _f(); } struct CMe { CMe(int); ~CMe(); };
struct CAct : CActor { RP CAct &f_AccessInternal(); void f_Add(int); DMibReturnsReachable() CAct &f_AccessReach(); };
inline TFP<void ()> g_Fn2; template <typename T> struct TCOn { static T fs(); };
template <typename T> struct THX { ~THX(); DMibReturnsReachable() T &f_AccessInternal(); void f_End(); T *m_p; }; template <typename T> struct TAX { TAX(int); TAX(TAX const &); ~TAX(); DMibReturnsReachable() THX<T> *operator -> () const; THX<T> *m_p; };
namespace NP { using FF = TFP<void ()>; template <typename T> using TV = TVP<T>;
struct CX { static CS *fs_Und(CS &_s); CInt *mp_pI; int m_n; void f_Me(int _n);
	void f01(int _a) { CX const *pC = nullptr; auto g = [&](int _i) { return _i + _a; }; auto &Spec = *mp_pI; TV<FF> v; for (int i = 0; i < _a; ++i) { auto f = [&](int _q) { if (auto *pO = Spec.m_By.f_Find(_q)) { v.f_Insert([pO, &pC, &g] { if (pC) (*pO)->f_On(g(1)); }); return true; } return false; }; f(i); } for (auto &x : v) x(); v.f_Clear(); } // C the command line
	void f02(int _a) { auto &Spec = *mp_pI; TV<FF> v; { CX const *pC = nullptr; auto g = [&](int _i) { return _i + _a; }; auto f = [&](int _q) { if (auto *pO = Spec.m_By.f_Find(_q)) { v.f_Insert([pO, &pC, &g] { if (pC) (*pO)->f_On(g(1)); }); return true; } return false; }; f(1); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: '_a' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:199: warning: 'pC' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:204: warning: 'g' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void f03(int _a) { CX const *pC = nullptr; auto &Spec = *mp_pI; TV<FF> v; auto f = [&](int _q) { if (auto *pO = Spec.m_By.f_FindR(_q)) v.f_Insert([pO, &pC] { if (pC) (*pO)->f_On(1); }); }; f(1); for (auto &x : v) x(); } // C declared a part
	TCFuture<int> f04(int _a) { CS s; TV<FF> v; TV<CS *> Cur; v.f_Insert([this, Files = NMib::fg_Move(Cur), &s]() mutable { for (auto p : Files) p->f_Set(s.f_Get()); f_Me(1); }); co_await fg_ParU(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // known, right: C the generation, U
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f05(int _a) { TV<FF> v; { CS s; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); } co_await fg_ParU(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f06(int _a) { CS s; TV<FF> v; TV<CS *> Cur; v.f_Insert([this, Files = NMib::fg_Move(Cur), &s]() mutable { for (auto p : Files) p->f_Set(s.f_Get()); f_Me(1); }); co_await fg_ParC(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // known, right: C the generation, C
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f07(int _a) { TV<FF> v; { CS s; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); } co_await fg_ParC(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f08(int _a) { CS s; TV<FF> v; TV<CS *> Cur; v.f_Insert([this, Files = NMib::fg_Move(Cur), &s]() mutable { for (auto p : Files) p->f_Set(s.f_Get()); f_Me(1); }); co_await fg_ParP(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // known, right: C the generation, P
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f09(int _a) { TV<FF> v; { CS s; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); } co_await fg_ParP(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f10(int _a) { CS s; TV<FF> v; TV<CS *> Cur; v.f_Insert([this, Files = NMib::fg_Move(Cur), &s]() mutable { for (auto p : Files) p->f_Set(s.f_Get()); f_Me(1); }); co_await fg_ParN(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // known, right: C the generation, N
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f11(int _a) { TV<FF> v; { CS s; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); } co_await fg_ParN(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f12(int _a) { CS s; TV<FF> v; TV<CS *> Cur; v.f_Insert([this, Files = NMib::fg_Move(Cur), &s]() mutable { for (auto p : Files) p->f_Set(s.f_Get()); f_Me(1); }); co_await fg_ParI(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // known, right: C the generation, I
// CHECK-MESSAGES: :[[@LINE-1]]:107: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f13(int _a) { TV<FF> v; { CS s; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); } co_await fg_ParI(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void f14(int _a) { CS s; TV<FF> v; TV<CS *> Cur; auto fA = [&](auto &&_x) { v.f_Insert([this, Files = NMib::fg_Move(Cur), &s]() mutable { for (auto p : Files) p->f_Set(s.f_Get()); f_Me(1); }); }; fA(1); for (auto &x : v) x(); } // known, right: C a moved list
// CHECK-MESSAGES: :[[@LINE-1]]:125: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void f15(int _a) { CS s; TV<FF> v; auto g = [&](CS const &_c) { s.f_Set(_c.f_Get()); }; TV<CS> L; for (auto &x : L) v.f_Insert([pS = &x, &g]() mutable { g(*pS); }); for (auto &x : v) x(); } // W an element of a list that is declared after the holder
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:135: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:140: warning: 'g' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void f16(int _a) { CS s; TV<FF> v; auto g = [&](CS const &_c) { s.f_Set(_c.f_Get()); }; v.f_Insert([&g]() mutable { g(CS()); }); for (auto &x : v) x(); } // W g is declared after v
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:103: warning: 'g' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f17(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_ParU(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // known, right: C given to U
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f18(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_ParC(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // known, right: C given to C
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f19(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_ParP(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // known, right: C given to P
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	TCFuture<int> f20(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_ParN(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // C given to N
	TCFuture<int> f21(int _a) { CS s; TV<FF> v; v.f_Insert([this, &s]() mutable { f_Me(s.f_Get()); }); co_await fg_ParI(v, [&](auto &&_f) { _f(); }, true); co_return 0; } // C given to I
	void f22(int _a) { TV<FF> v; { CS s; auto *p = fs_Und(s); v.f_Insert([p] { p->f_Set(1); }); } for (auto &x : v) x(); } // W by an undeclared function
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void f23(int _a) { TV<FF> v; { CS s; TMF<CS *> m; auto *p = m.f_Find(1); v.f_Insert([p] { (*p)->f_Set(1); }); } for (auto &x : v) x(); } // W out of a local
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void f24(int _a) { TV<FF> v; auto *p = mp_pI->m_By.f_Find(_a); v.f_Insert([p] { (*p)->f_On(1); }); for (auto &x : v) x(); } // C out of a member
	void f25(int _a) { TV<FF> v; { CS s; CS *a[2] = {&s, nullptr}; auto *p = a[0]; v.f_Insert([p] { p->f_Set(1); }); } for (auto &x : v) x(); } // W out of an array
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
	void f26(int _a) { TV<FF> v; { CS s; auto g = [&]() -> CS & { return s; }; auto *p = fs_Und(g()); v.f_Insert([p] { p->f_Set(1); }); } for (auto &x : v) x(); } // W by a closure and an undeclared function
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}; }
namespace NQX { using FF = TFP<void ()>;
void g01() { CCatS() % [&]() { [&]() { TAX<CAct> a(1); auto &r = a->f_AccessInternal(); TVS<FF> v; v.f_SetLen(2); for (int i = 0; i < 2; ++i) { CMe m(1); for (auto &x : v) { x = [&] { (void)r.f_Add(1); }; } for (auto &x : v) x(); } }(); }; } // C the actor's elements
void g02() { CCatS() % [&]() { [&]() { TAX<CAct> a(1); auto &r = a->f_AccessInternal(); TLP<FF> v; for (int i = 0; i < 2; ++i) { v.f_Insert([&] { (void)r.f_Add(1); }); while (!v.f_IsEmpty()) { auto &f = v.f_GetFirst(); f(); v.f_Remove(f); } } }(); }; } // C the actor's list
void g03() { CCatS() % [&]() { [&]() { TVS<FF> v; v.f_SetLen(2); { TAX<CAct> a(1); auto &r = a->f_AccessInternal(); for (auto &x : v) { x = [&] { (void)r.f_Add(1); }; } } for (auto &x : v) x(); }(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void g04() { CCatS() % [&]() { [&]() { TLP<FF> v; { TAX<CAct> a(1); auto &r = a->f_AccessInternal(); v.f_Insert([&] { (void)r.f_Add(1); }); } while (!v.f_IsEmpty()) { auto &f = v.f_GetFirst(); f(); } }(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void g05() { CCatS() % [&]() { [&]() { TAX<CAct> a(1); auto &r = a->f_AccessInternal(); TVS<FF> v; for (auto &x : v) { x = [&] { (void)r.f_Add(1); }; } for (auto &x : v) x(); }(); }; } // C reachable
void g06() { CCatS() % [&]() { [&]() { TAX<CAct> a(1); auto &r = a->f_AccessInternal(); TLP<FF> v; v.f_Insert([&] { (void)r.f_Add(1); }); while (!v.f_IsEmpty()) { auto &f = v.f_GetFirst(); f(); } }(); }; } // C no removal
void g07() { CCatS() % [&]() { [&]() { CS s; TLP<FF> v; v.f_Insert([&] { s.f_Set(1); }); auto &f = v.f_GetFirst(); f(); v.f_Remove(f); }(); }; } // C a local, removed
void g08() { TLP<FF> o; { CS s; TLP<FF> v; v.f_Insert([&] { s.f_Set(1); }); auto &f = v.f_GetFirst(); o.f_Remove(f); } } // W given to another list
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void g09() { CS s; TLP<FF> v; v.f_Insert([&] { s.f_Set(1); }); auto &f = v.f_GetFirst(); g_Fn2 = f; v.f_Remove(f); } // W and stored
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NQA { using FF = TFP<void ()>;
void g01() { CCatS() % [&]() { [&]() { NMib::NStorage::TCSharedPointer<CAct> a = new CAct; auto &r = a->f_AccessInternal(); TVS<FF> v; v.f_SetLen(2); for (int i = 0; i < 2; ++i) { CMe m(1); for (auto &x : v) { x = [&] { (void)r.f_Add(1); }; } for (auto &x : v) x(); } }(); }; } // C the actor's elements
void g02() { CCatS() % [&]() { [&]() { NMib::NStorage::TCSharedPointer<CAct> a = new CAct; auto &r = a->f_AccessInternal(); TLP<FF> v; for (int i = 0; i < 2; ++i) { v.f_Insert([&] { (void)r.f_Add(1); }); while (!v.f_IsEmpty()) { auto &f = v.f_GetFirst(); f(); v.f_Remove(f); } } }(); }; } // C the actor's list
void g03() { CCatS() % [&]() { [&]() { TVS<FF> v; v.f_SetLen(2); { NMib::NStorage::TCSharedPointer<CAct> a = new CAct; auto &r = a->f_AccessInternal(); for (auto &x : v) { x = [&] { (void)r.f_Add(1); }; } } for (auto &x : v) x(); }(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:178: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void g04() { CCatS() % [&]() { [&]() { TLP<FF> v; { NMib::NStorage::TCSharedPointer<CAct> a = new CAct; auto &r = a->f_AccessInternal(); v.f_Insert([&] { (void)r.f_Add(1); }); } while (!v.f_IsEmpty()) { auto &f = v.f_GetFirst(); f(); } }(); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:150: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void g05() { CCatS() % [&]() { [&]() { NMib::NStorage::TCSharedPointer<CAct> a = new CAct; auto &r = a->f_AccessReach(); TVS<FF> v; for (auto &x : v) { x = [&] { (void)r.f_Add(1); }; } for (auto &x : v) x(); }(); }; } // known, right: C reachable
// CHECK-MESSAGES: :[[@LINE-1]]:158: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void g06() { CCatS() % [&]() { [&]() { NMib::NStorage::TCSharedPointer<CAct> a = new CAct; auto &r = a->f_AccessInternal(); TLP<FF> v; v.f_Insert([&] { (void)r.f_Add(1); }); while (!v.f_IsEmpty()) { auto &f = v.f_GetFirst(); f(); } }(); }; } // C no removal
void g07() { CCatS() % [&]() { [&]() { CS s; TLP<FF> v; v.f_Insert([&] { s.f_Set(1); }); auto &f = v.f_GetFirst(); f(); v.f_Remove(f); }(); }; } // C a local, removed
void g08() { TLP<FF> o; { CS s; TLP<FF> v; v.f_Insert([&] { s.f_Set(1); }); auto &f = v.f_GetFirst(); o.f_Remove(f); } } // W given to another list
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void g09() { CS s; TLP<FF> v; v.f_Insert([&] { s.f_Set(1); }); auto &f = v.f_GetFirst(); g_Fn2 = f; v.f_Remove(f); } // W and stored
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
