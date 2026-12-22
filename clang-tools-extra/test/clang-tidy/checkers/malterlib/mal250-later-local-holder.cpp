// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -I %S/Inputs

// What a closure, or a view, refers to and is kept in a local that is declared after it, which ends before it (7.5.2): a list, an
// element of one, a member of a struct, a handler, also in a closure in place. The wrong twin of each declares the holder first. W is a defect, C is right;
// "known" marks a line whose report differs from that.

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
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
struct CDB { template <typename F> TCFuture<int> operator / (DMibRunsGivenFunctionBeforeCompletion F &&_f) const; }; template <typename F> TCFuture<int> CDB::operator / (F &&_f) const { _f(); return {}; }
struct CDC { template <typename F> TCFuture<int> operator / (DMibRunsToCompletion F &&_f) const; }; template <typename F> TCFuture<int> CDC::operator / (F &&_f) const { _f(); return {}; }
struct CDI { template <typename F> TCFuture<int> operator / (DMibRunsGivenFunctionInPlace F &&_f) const; }; template <typename F> TCFuture<int> CDI::operator / (F &&_f) const { _f(); return {}; }
struct CDN { template <typename F> TCFuture<int> operator / ( F &&_f) const; }; template <typename F> TCFuture<int> CDN::operator / (F &&_f) const { _f(); return {}; }
namespace NAKK { using FF = TFK<void ()>; template <typename T> using TV = TVK<T>;
struct COpt { FF m_fCheck; int m_n = 0; }; int fg_Find(COpt const &_o); CS fs_Man(int _n, FF const &_f); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; CPar fs_L(int _n, FF const &_f); struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void f_Block(); };
void a01() { CS s; TV<FF> v; v.f_Insert([&] { s.f_Set(1); }); for (auto &f : v) f(); } // C a later vector, direct (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { TV<FF> v; { CS s; v.f_Insert([&] { s.f_Set(1); }); } for (auto &f : v) f(); } // W an earlier one
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a03() { fg_InPl([&] { CS s; TV<FF> v; v.f_Insert([&] { s.f_Set(1); }); for (auto &f : v) f(); }); } // C nested (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { fg_InPl([&] { TV<FF> v; { CS s; v.f_Insert([&] { s.f_Set(1); }); } for (auto &f : v) f(); }); } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a05(CS *_p) { CS *p = _p; TV<FF> v; v.f_Insert([&p] { p->f_Set(1); }); for (auto &f : v) f(); } // C a pointer by reference (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06(CS *_p) { TV<FF> v; { CS *p = _p; v.f_Insert([&p] { p->f_Set(1); }); } for (auto &f : v) f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a07() { CS s; CS t; TV<FF> v; v.f_Insert([t, &s] { s.f_Set(t.f_Get()); }); for (auto &f : v) f(); } // C one by copy (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CS s; TV<FF> v; v.f_Insert(); for (auto &f : v) f = [&] { s.f_Set(1); }; for (auto &f : v) f(); } // known, right: C an element assigned (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:67: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a09() { TV<FF> v; v.f_Insert(); { CS s; for (auto &f : v) f = [&] { s.f_Set(1); }; } for (auto &f : v) f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a10() { CS s; COpt o; o.m_fCheck = [&] { s.f_Set(1); }; fg_Find(o); } // known, right: C a member assigned
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a11() { COpt o; { CS s; o.m_fCheck = [&] { s.f_Set(1); }; } o.m_fCheck(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but what refers to it is kept here in 'o', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:44: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a12() { CS s; auto l = [t = s]() mutable { COpt o; o.m_fCheck = [&] { t.f_Set(1); }; o.m_fCheck(); }; l(); } // C an init capture
auto a13() { CS s; return [t = s]() mutable { COpt o; o.m_fCheck = [&] { t.f_Set(1); }; o.m_fCheck(); }; } // C in a closure that leaves
auto a14() { CS s; return [t = s]() mutable { auto m = fs_Man(1, [&] { t.f_Set(1); }); return m; }; } // C? given to a function to const, the result is a later local
void a15() { CS s; auto m = fs_Man(1, [&] { s.f_Set(1); }); } // C? direct
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a16() { CS s; CH h; CPar p = fs_L(1, [&] { s.f_Set(1); }); h.f_Add(p); h.f_Block(); } // C? a handler
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a17() { CS s; CH h; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_Add(p); h.f_Block(); } // C? its member
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a18() { CS s; CH h; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_AddC(p); h.f_Block(); } // C keeps a copy (reported, known false until a destructor's body is asked: R211)
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a19() { CH h; { CS s; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_AddC(p); } h.f_Block(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a20() { TMK<CRule> Rules; TV<CBuild> Builds; auto f = [&](int _n) { auto &r = Rules[_n]; auto &b = Builds.f_Insert(); b.m_pRule = &r; }; f(1); } // C a view in a later vector's element
void a21() { TV<CBuild> Builds; { TMK<CRule> Rules; auto f = [&](int _n) { auto &r = Rules[_n]; auto &b = Builds.f_Insert(); b.m_pRule = &r; }; f(1); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is declared {{.*}}
void a22() { TMK<CRule> Rules; TV<CBuild> Builds; auto &r = Rules[1]; auto &b = Builds.f_Insert(); b.m_pRule = &r; } // C direct
void a23() { TV<CBuild> Builds; { TMK<CRule> Rules; auto &r = Rules[1]; auto &b = Builds.f_Insert(); b.m_pRule = &r; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is declared {{.*}}
struct CSec { void f_Reg(int _n, FF &&_f); void f_RegC(int _n, KC FF &&_f); }; struct CSpec { CSpec(); ~CSpec(); CSec f_AddSec(int); RP CSec f_AddSecP(int); }; template <typename T> struct TSh { TSh(int); TSh(TSh const &); ~TSh(); T *operator -> () const; T *m_p; }; struct CCl { CCl(TSh<CSpec> const &_p); ~CCl(); int f_Run(); };
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'f_AddSecP' is declared to return a part of what it is given (DMibReturnsPart), but it returns {{.*}}
void a24() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; TSh<CSpec> pS(1); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); CCl c(pS); c.f_Run(); } } // ? RunParams
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a25() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; TSh<CSpec> pS(1); auto Sec = pS->f_AddSecP(1); Sec.f_RegC(1, fC(&s)); CCl c(pS); c.f_Run(); } } // ? declared
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a26() { fg_InPl([&] { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; TSh<CSpec> pS(1); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); CCl c(pS); c.f_Run(); } }); } // ? nested
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a27() { fg_InPl([&] { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; TSh<CSpec> pS(1); auto Sec = pS->f_AddSecP(1); Sec.f_RegC(1, fC(&s)); CCl c(pS); c.f_Run(); } }); } // ? nested, declared
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a28() { fg_InPl([&] { CS s; COpt o; o.m_fCheck = [&] { s.f_Set(1); }; fg_Find(o); }); } // known, right: C nested member
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a29() { fg_InPl([&] { CS s; TV<FF> v; v.f_Insert(); for (auto &f : v) f = [&] { s.f_Set(1); }; for (auto &f : v) f(); }); } // known, right: C nested element (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 's' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a30() { fg_InPl([&] { CS s; CH h; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_AddC(p); h.f_Block(); }); } // C nested handler (reported, known false until a destructor's body is asked: R211)
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
}
namespace NAKU { using FF = TFU<void ()>; template <typename T> using TV = TVK<T>;
struct COpt { FF m_fCheck; int m_n = 0; }; int fg_Find(COpt const &_o); CS fs_Man(int _n, FF const &_f); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; CPar fs_L(int _n, FF const &_f); struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void f_Block(); };
void a01() { CS s; TV<FF> v; v.f_Insert([&] { s.f_Set(1); }); for (auto &f : v) f(); } // C a later vector, direct (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a02() { TV<FF> v; { CS s; v.f_Insert([&] { s.f_Set(1); }); } for (auto &f : v) f(); } // W an earlier one
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a03() { fg_InPl([&] { CS s; TV<FF> v; v.f_Insert([&] { s.f_Set(1); }); for (auto &f : v) f(); }); } // C nested (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a04() { fg_InPl([&] { TV<FF> v; { CS s; v.f_Insert([&] { s.f_Set(1); }); } for (auto &f : v) f(); }); } // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a05(CS *_p) { CS *p = _p; TV<FF> v; v.f_Insert([&p] { p->f_Set(1); }); for (auto &f : v) f(); } // C a pointer by reference (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a06(CS *_p) { TV<FF> v; { CS *p = _p; v.f_Insert([&p] { p->f_Set(1); }); } for (auto &f : v) f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a07() { CS s; CS t; TV<FF> v; v.f_Insert([t, &s] { s.f_Set(t.f_Get()); }); for (auto &f : v) f(); } // C one by copy (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void a08() { CS s; TV<FF> v; v.f_Insert(); for (auto &f : v) f = [&] { s.f_Set(1); }; for (auto &f : v) f(); } // known, right: C an element assigned
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a09() { TV<FF> v; v.f_Insert(); { CS s; for (auto &f : v) f = [&] { s.f_Set(1); }; } for (auto &f : v) f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a10() { CS s; COpt o; o.m_fCheck = [&] { s.f_Set(1); }; fg_Find(o); } // known, right: C a member assigned
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a11() { COpt o; { CS s; o.m_fCheck = [&] { s.f_Set(1); }; } o.m_fCheck(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a12() { CS s; auto l = [t = s]() mutable { COpt o; o.m_fCheck = [&] { t.f_Set(1); }; o.m_fCheck(); }; l(); } // known, right: C an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 't' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
auto a13() { CS s; return [t = s]() mutable { COpt o; o.m_fCheck = [&] { t.f_Set(1); }; o.m_fCheck(); }; } // C in a closure that leaves
auto a14() { CS s; return [t = s]() mutable { auto m = fs_Man(1, [&] { t.f_Set(1); }); return m; }; } // C? given to a function to const, the result is a later local
void a15() { CS s; auto m = fs_Man(1, [&] { s.f_Set(1); }); } // C? direct
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a16() { CS s; CH h; CPar p = fs_L(1, [&] { s.f_Set(1); }); h.f_Add(p); h.f_Block(); } // C? a handler
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a17() { CS s; CH h; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_Add(p); h.f_Block(); } // C? its member
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a18() { CS s; CH h; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_AddC(p); h.f_Block(); } // known, right: C keeps a copy
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a19() { CH h; { CS s; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_AddC(p); } h.f_Block(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a20() { TMK<CRule> Rules; TV<CBuild> Builds; auto f = [&](int _n) { auto &r = Rules[_n]; auto &b = Builds.f_Insert(); b.m_pRule = &r; }; f(1); } // C a view in a later vector's element
void a21() { TV<CBuild> Builds; { TMK<CRule> Rules; auto f = [&](int _n) { auto &r = Rules[_n]; auto &b = Builds.f_Insert(); b.m_pRule = &r; }; f(1); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is declared {{.*}}
void a22() { TMK<CRule> Rules; TV<CBuild> Builds; auto &r = Rules[1]; auto &b = Builds.f_Insert(); b.m_pRule = &r; } // C direct
void a23() { TV<CBuild> Builds; { TMK<CRule> Rules; auto &r = Rules[1]; auto &b = Builds.f_Insert(); b.m_pRule = &r; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 'Rules' ends with its scope, but what refers to it is kept here in 'Builds', which is declared {{.*}}
struct CSec { void f_Reg(int _n, FF &&_f); void f_RegC(int _n, KC FF &&_f); }; struct CSpec { CSpec(); ~CSpec(); CSec f_AddSec(int); RP CSec f_AddSecP(int); }; template <typename T> struct TSh { TSh(int); TSh(TSh const &); ~TSh(); T *operator -> () const; T *m_p; }; struct CCl { CCl(TSh<CSpec> const &_p); ~CCl(); int f_Run(); };
// CHECK-MESSAGES: :[[@LINE-1]]:142: warning: 'f_AddSecP' is declared to return a part of what it is given (DMibReturnsPart), but it returns {{.*}}
void a24() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; TSh<CSpec> pS(1); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); CCl c(pS); c.f_Run(); } } // ? RunParams
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a25() { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; TSh<CSpec> pS(1); auto Sec = pS->f_AddSecP(1); Sec.f_RegC(1, fC(&s)); CCl c(pS); c.f_Run(); } } // ? declared
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a26() { fg_InPl([&] { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; TSh<CSpec> pS(1); auto Sec = pS->f_AddSec(1); Sec.f_Reg(1, fC(&s)); CCl c(pS); c.f_Run(); } }); } // ? nested
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a27() { fg_InPl([&] { auto fC = [](CS *_p) { return [_p] { _p->f_Set(1); }; }; { CS s; TSh<CSpec> pS(1); auto Sec = pS->f_AddSecP(1); Sec.f_RegC(1, fC(&s)); CCl c(pS); c.f_Run(); } }); } // ? nested, declared
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a28() { fg_InPl([&] { CS s; COpt o; o.m_fCheck = [&] { s.f_Set(1); }; fg_Find(o); }); } // known, right: C nested member
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a29() { fg_InPl([&] { CS s; TV<FF> v; v.f_Insert(); for (auto &f : v) f = [&] { s.f_Set(1); }; for (auto &f : v) f(); }); } // known, right: C nested element
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void a30() { fg_InPl([&] { CS s; CH h; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_AddC(p); h.f_Block(); }); } // known, right: C nested handler
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NCP { using FF = TFP<void ()>; template <typename T> using TV = TVP<T>; struct COpt { FF m_fCheck; int m_n = 0; }; int fg_Find(COpt const &_o); CS fs_Man(int _n, FF const &_f); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; CPar fs_L(int _n, FF const &_f); struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void f_Block(); };
void c01(CS *_p, int _n) { CS s; TV<FF> v; auto f = [&] { v.f_Insert([&] { s.f_Set(1); }); }; f(); for (auto &x : v) x(); } // C vector
void c02(CS *_p, int _n) { TV<FF> v; { CS s; auto f = [&] { v.f_Insert([&] { s.f_Set(1); }); }; f(); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c03(CS *_p, int _n) { CS *p = _p; auto g = [&](int _i) { return _i + _n; }; TV<FF> v; auto f = [&](CS *_q) { v.f_Insert([_q, &p, &g] { if (p) _q->f_Set(g(1)); }); }; f(_p); for (auto &x : v) x(); } // C (known false before): the command line, by what the named closure captures (R248)
void c04(CS *_p, int _n) { TV<FF> v; { CS *p = _p; auto g = [&](int _i) { return _i + _n; }; auto f = [&](CS *_q) { v.f_Insert([_q, &p, &g] { if (p) _q->f_Set(g(1)); }); }; f(_p); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:134: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:138: warning: 'g' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c05(CS *_p, int _n) { CS s; TV<FF> v; v.f_Insert(); auto f = [&] { for (auto &x : v) x = [&] { s.f_Set(1); }; }; f(); for (auto &x : v) x(); } // C element
void c06(CS *_p, int _n) { TV<FF> v; v.f_Insert(); { CS s; auto f = [&] { for (auto &x : v) x = [&] { s.f_Set(1); }; }; f(); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c07(CS *_p, int _n) { CS s; COpt o; auto f = [&] { o.m_fCheck = [&] { s.f_Set(1); }; }; f(); o.m_fCheck(); } // C member
void c08(CS *_p, int _n) { COpt o; { CS s; auto f = [&] { o.m_fCheck = [&] { s.f_Set(1); }; }; f(); } o.m_fCheck(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c09(CS *_p, int _n) { TAc<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert(); for (auto &x : v) x = [&] { r.f_Set(1); }; for (auto &x : v) x(); } // known, right: C what an owner owns, element
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c10(CS *_p, int _n) { TAc<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert([&] { r.f_Set(1); }); for (auto &x : v) x(); } // known, right: C the same, vector
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c11(CS *_p, int _n) { TV<FF> v; { TAc<CS> a(1); auto &r = a->f_Me(); v.f_Insert([&] { r.f_Set(1); }); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c12(CS *_p, int _n) { [&] { TAc<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert(); for (auto &x : v) x = [&] { r.f_Set(1); }; for (auto &x : v) x(); }(); } // known, right: C at once
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c13(CS *_p, int _n) { [&] { TAR<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert(); for (auto &x : v) x = [&] { r.f_Set(1); }; for (auto &x : v) x(); }(); } // known, right: C declared
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c14(CS *_p, int _n) { [&] { TAR<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert([&] { r.f_Set(1); }); for (auto &x : v) x(); }(); } // known, right: C
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c15(CS *_p, int _n) { TAc<int> p(1); CGl() / [n = _n, q = p] { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }; } // C an init capture, to const
void c16(CS *_p, int _n) { TAc<int> p(1); CGl() / [n = _n, q = p] { COpt o; o.m_fCheck = [&] { fg_Chk(q); }; return fg_Find(o); }; } // C an init capture, member
void c17(CS *_p, int _n) { TAc<int> p(1); fg_Und([n = _n, q = p] { COpt o; o.m_fCheck = [&] { fg_Chk(q); }; return fg_Find(o); }); } // C
void c18(CS *_p, int _n) { TAc<int> p(1); COpt o; fg_Und([&, q = p] { o.m_fCheck = [&] { fg_Chk(q); }; }); fg_Find(o); } // W an init capture that ends first
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'o' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c19(CS *_p, int _n) { CS s; CH h; auto f = [&](int _i) { CPar p = fs_L(1, [&, _i] { s.f_Set(_i); }); h.f_AddC(p); }; f(1); h.f_Block(); } // C? a handler around
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c20(CS *_p, int _n) { CH h; { CS s; auto f = [&](int _i) { CPar p = fs_L(1, [&, _i] { s.f_Set(_i); }); h.f_AddC(p); }; f(1); } h.f_Block(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c21(CS *_p, int _n) { CS s; CH h; auto f = [&](int _i) { CPar p; p.m_f = [&, _i] { s.f_Set(_i); }; h.f_AddC(p); }; f(1); h.f_Block(); } // C
void c22(CS *_p, int _n) { CH h; { CS s; auto f = [&](int _i) { CPar p; p.m_f = [&, _i] { s.f_Set(_i); }; h.f_AddC(p); }; f(1); } h.f_Block(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c23(CS *_p, int _n) { CH h; auto f = [&](int _i) { CPar p; p.m_f = [&] { h.f_Block(); ++_i; }; h.f_AddC(p); }; f(1); h.f_Block(); } // W a parameter of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'h' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c24(CS *_p, int _n) { TMK<CRule> R; TV<CBuild> v; auto f = [&](int _i) { auto &r = R[_i]; auto &b = v.f_Insert(); b.m_pRule = &r; }; f(1); } // C the generator
void c25(CS *_p, int _n) { TV<CBuild> v; { TMK<CRule> R; auto f = [&](int _i) { auto &r = R[_i]; auto &b = v.f_Insert(); b.m_pRule = &r; }; f(1); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'R' ends with its scope, but what refers to it is kept here in 'v', which is declared in a scop{{.*}}
void c26(CS *_p, int _n) { CRule R; TV<CBuild> v; auto f = [&](int _i) { auto &b = v.f_Insert(); b.m_pRule = &R; }; f(1); } // C
void c27(CS *_p, int _n) { CRule R; TV<CBuild> v; auto f = [&](int _i) { v.f_Insert().m_pRule = &R; }; f(1); } // C
void c28(CS *_p, int _n) { CRule R; CBuild b; auto f = [&](int _i) { auto &c = b; c.m_pRule = &R; }; f(1); } // C
}
namespace NCK { using FF = TFK<void ()>; template <typename T> using TV = TVK<T>; struct COpt { FF m_fCheck; int m_n = 0; }; int fg_Find(COpt const &_o); CS fs_Man(int _n, FF const &_f); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; CPar fs_L(int _n, FF const &_f); struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void f_Block(); };
void c01(CS *_p, int _n) { CS s; TV<FF> v; auto f = [&] { v.f_Insert([&] { s.f_Set(1); }); }; f(); for (auto &x : v) x(); } // C vector
void c02(CS *_p, int _n) { TV<FF> v; { CS s; auto f = [&] { v.f_Insert([&] { s.f_Set(1); }); }; f(); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c03(CS *_p, int _n) { CS *p = _p; auto g = [&](int _i) { return _i + _n; }; TV<FF> v; auto f = [&](CS *_q) { v.f_Insert([_q, &p, &g] { if (p) _q->f_Set(g(1)); }); }; f(_p); for (auto &x : v) x(); } // C the command line (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that {{.*}}
void c04(CS *_p, int _n) { TV<FF> v; { CS *p = _p; auto g = [&](int _i) { return _i + _n; }; auto f = [&](CS *_q) { v.f_Insert([_q, &p, &g] { if (p) _q->f_Set(g(1)); }); }; f(_p); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_n' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:134: warning: 'p' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:138: warning: 'g' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c05(CS *_p, int _n) { CS s; TV<FF> v; v.f_Insert(); auto f = [&] { for (auto &x : v) x = [&] { s.f_Set(1); }; }; f(); for (auto &x : v) x(); } // C element
void c06(CS *_p, int _n) { TV<FF> v; v.f_Insert(); { CS s; auto f = [&] { for (auto &x : v) x = [&] { s.f_Set(1); }; }; f(); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: 's' ends with its scope, but what refers to it is kept here in 'v', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:98: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c07(CS *_p, int _n) { CS s; COpt o; auto f = [&] { o.m_fCheck = [&] { s.f_Set(1); }; }; f(); o.m_fCheck(); } // C member
void c08(CS *_p, int _n) { COpt o; { CS s; auto f = [&] { o.m_fCheck = [&] { s.f_Set(1); }; }; f(); } o.m_fCheck(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 's' ends with its scope, but what refers to it is kept here in 'o', which is declared in a scop{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c09(CS *_p, int _n) { TAc<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert(); for (auto &x : v) x = [&] { r.f_Set(1); }; for (auto &x : v) x(); } // known, right: C what an owner owns, element
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'a' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:110: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c10(CS *_p, int _n) { TAc<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert([&] { r.f_Set(1); }); for (auto &x : v) x(); } // known, right: C the same, vector
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c11(CS *_p, int _n) { TV<FF> v; { TAc<CS> a(1); auto &r = a->f_Me(); v.f_Insert([&] { r.f_Set(1); }); } for (auto &x : v) x(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c12(CS *_p, int _n) { [&] { TAc<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert(); for (auto &x : v) x = [&] { r.f_Set(1); }; for (auto &x : v) x(); }(); } // known, right: C at once
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'a' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:116: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c13(CS *_p, int _n) { [&] { TAR<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert(); for (auto &x : v) x = [&] { r.f_Set(1); }; for (auto &x : v) x(); }(); } // known, right: C declared
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 'a' ends with its scope, but what is kept here refers to it (given to a parameter declared DMib{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:116: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c14(CS *_p, int _n) { [&] { TAR<CS> a(1); auto &r = a->f_Me(); TV<FF> v; v.f_Insert([&] { r.f_Set(1); }); for (auto &x : v) x(); }(); } // known, right: C
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'a' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void c15(CS *_p, int _n) { TAc<int> p(1); CGl() / [n = _n, q = p] { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }; } // C an init capture, to const
void c16(CS *_p, int _n) { TAc<int> p(1); CGl() / [n = _n, q = p] { COpt o; o.m_fCheck = [&] { fg_Chk(q); }; return fg_Find(o); }; } // C an init capture, member
void c17(CS *_p, int _n) { TAc<int> p(1); fg_Und([n = _n, q = p] { COpt o; o.m_fCheck = [&] { fg_Chk(q); }; return fg_Find(o); }); } // C
void c18(CS *_p, int _n) { TAc<int> p(1); COpt o; fg_Und([&, q = p] { o.m_fCheck = [&] { fg_Chk(q); }; }); fg_Find(o); } // W an init capture that ends first
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'o' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c19(CS *_p, int _n) { CS s; CH h; auto f = [&](int _i) { CPar p = fs_L(1, [&, _i] { s.f_Set(_i); }); h.f_AddC(p); }; f(1); h.f_Block(); } // C? a handler around
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c20(CS *_p, int _n) { CH h; { CS s; auto f = [&](int _i) { CPar p = fs_L(1, [&, _i] { s.f_Set(_i); }); h.f_AddC(p); }; f(1); } h.f_Block(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c21(CS *_p, int _n) { CS s; CH h; auto f = [&](int _i) { CPar p; p.m_f = [&, _i] { s.f_Set(_i); }; h.f_AddC(p); }; f(1); h.f_Block(); } // C
void c22(CS *_p, int _n) { CH h; { CS s; auto f = [&](int _i) { CPar p; p.m_f = [&, _i] { s.f_Set(_i); }; h.f_AddC(p); }; f(1); } h.f_Block(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c23(CS *_p, int _n) { CH h; auto f = [&](int _i) { CPar p; p.m_f = [&] { h.f_Block(); ++_i; }; h.f_AddC(p); }; f(1); h.f_Block(); } // W a parameter of the closure
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: '_i' ends with its scope, but a view of it (its address, a reference to it or to a part of it, {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:74: warning: 'h' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void c24(CS *_p, int _n) { TMK<CRule> R; TV<CBuild> v; auto f = [&](int _i) { auto &r = R[_i]; auto &b = v.f_Insert(); b.m_pRule = &r; }; f(1); } // C the generator
void c25(CS *_p, int _n) { TV<CBuild> v; { TMK<CRule> R; auto f = [&](int _i) { auto &r = R[_i]; auto &b = v.f_Insert(); b.m_pRule = &r; }; f(1); } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'R' ends with its scope, but what refers to it is kept here in 'v', which is declared in a scop{{.*}}
void c26(CS *_p, int _n) { CRule R; TV<CBuild> v; auto f = [&](int _i) { auto &b = v.f_Insert(); b.m_pRule = &R; }; f(1); } // C
void c27(CS *_p, int _n) { CRule R; TV<CBuild> v; auto f = [&](int _i) { v.f_Insert().m_pRule = &R; }; f(1); } // C
void c28(CS *_p, int _n) { CRule R; CBuild b; auto f = [&](int _i) { auto &c = b; c.m_pRule = &R; }; f(1); } // C
}
namespace NDPN { using FF = TFP<void ()>; template <typename T> using TV = TVP<T>; struct COpt { COpt(); COpt(int); ~COpt(); FF m_fCheck; int m_n = 0; }; TV<int> fg_Find( COpt const &_o); CS fs_Man(int _n,  FF const &_f, int *_p = nullptr); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; CPar fs_L(int _n,  FF const &_f); struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void *f_AddR(RP CPar const &_p); void f_Block(); };
TCFuture<int> d01(CS *_p, int _n) { TAc<int> p(1); co_await (CDB() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // known, right: C manifest in DMibRunsGivenFunctionBeforeCompletion
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'q' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d02(CS *_p, int _n) { TAc<int> p(1); co_await (CDB() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // known, right: C options in DMibRunsGivenFunctionBeforeCompletion
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'q' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d03(CS *_p, int _n) { TAc<int> p(1); co_await (CDC() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in DMibRunsToCompletion
TCFuture<int> d04(CS *_p, int _n) { TAc<int> p(1); co_await (CDC() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // C options in DMibRunsToCompletion
TCFuture<int> d05(CS *_p, int _n) { TAc<int> p(1); co_await (CDI() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // known, right: C manifest in DMibRunsGivenFunctionInPlace
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'q' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d06(CS *_p, int _n) { TAc<int> p(1); co_await (CDI() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // known, right: C options in DMibRunsGivenFunctionInPlace
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'q' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d07(CS *_p, int _n) { TAc<int> p(1); co_await (CDN() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in undeclared
TCFuture<int> d08(CS *_p, int _n) { TAc<int> p(1); co_await (CDN() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // C options in undeclared
TCFuture<int> d09(CS *_p, int _n) { CS s; CH h; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p = fs_L(1, [&, i] { s.f_Set(i); }); p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); h.f_Block(); co_return 0; } // known, right: C a handler around, by a call
// CHECK-MESSAGES: :[[@LINE-1]]:114: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:147: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d10(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p = fs_L(1, [&, i] { s.f_Set(i); }); h.f_AddC(p); } }; f(); } h.f_Block(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d11(CS *_p, int _n) { CS s; CH h; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p; p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); h.f_Block(); co_return 0; } // C member only
TCFuture<int> d12(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p; p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); } h.f_Block(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d13(CS *_p, int _n) { CS s; CH h; auto f = [&]() { NMib::NStorage::TCSharedPointer<CS> q; CPar p; p.m_g = [&, q] { s.f_Set(q->m_n); }; h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // C with an owner by copy
TCFuture<int> d14(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p; p.m_g = [&] { s.f_Set(1); }; h.f_Add(p); }; f(); h.f_Block(); co_return 0; } // C? to const, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d15(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p = fs_L(1, [&] { s.f_Set(1); }); h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // known, right: C by a call only
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d16(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { CPar p = fs_L(1, [&] { s.f_Set(1); }); h.f_AddC(p); }; f(); } h.f_Block(); co_return 0; } // W by a call only
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d17(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p = fs_L(1, FF()); p.m_g = [&] { s.f_Set(1); }; h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // known, right: C a member of what a call gave
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d18(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { CPar p = fs_L(1, FF()); p.m_g = [&] { s.f_Set(1); }; h.f_AddC(p); }; f(); } h.f_Block(); co_return 0; } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d19(CS *_p, int _n) { CH h; { NMib::NStorage::TCSharedPointer<FF> q; { CS s; *q = [&] { s.f_Set(1); }; auto f = [&]() { CPar p; p.m_g = [q] { (*q)(); }; h.f_AddC(p); }; f(); } } h.f_Block(); co_return 0; } // W through what a shared owner owns
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NDPI { using FF = TFP<void ()>; template <typename T> using TV = TVP<T>; struct COpt { COpt(); COpt(int); ~COpt(); FF m_fCheck; int m_n = 0; }; TV<int> fg_Find(DMibRunsGivenFunctionInPlace COpt const &_o); CS fs_Man(int _n, DMibRunsGivenFunctionInPlace FF const &_f, int *_p = nullptr); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; CPar fs_L(int _n, DMibRunsGivenFunctionInPlace FF const &_f); struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void *f_AddR(RP CPar const &_p); void f_Block(); };
TCFuture<int> d01(CS *_p, int _n) { TAc<int> p(1); co_await (CDB() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in DMibRunsGivenFunctionBeforeCompletion
TCFuture<int> d02(CS *_p, int _n) { TAc<int> p(1); co_await (CDB() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // C options in DMibRunsGivenFunctionBeforeCompletion
TCFuture<int> d03(CS *_p, int _n) { TAc<int> p(1); co_await (CDC() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in DMibRunsToCompletion
TCFuture<int> d04(CS *_p, int _n) { TAc<int> p(1); co_await (CDC() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // C options in DMibRunsToCompletion
TCFuture<int> d05(CS *_p, int _n) { TAc<int> p(1); co_await (CDI() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in DMibRunsGivenFunctionInPlace
TCFuture<int> d06(CS *_p, int _n) { TAc<int> p(1); co_await (CDI() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // C options in DMibRunsGivenFunctionInPlace
TCFuture<int> d07(CS *_p, int _n) { TAc<int> p(1); co_await (CDN() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in undeclared
TCFuture<int> d08(CS *_p, int _n) { TAc<int> p(1); co_await (CDN() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // C options in undeclared
TCFuture<int> d09(CS *_p, int _n) { CS s; CH h; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p = fs_L(1, [&, i] { s.f_Set(i); }); p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); h.f_Block(); co_return 0; } // known, right: C a handler around, by a call
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d10(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p = fs_L(1, [&, i] { s.f_Set(i); }); h.f_AddC(p); } }; f(); } h.f_Block(); co_return 0; } // known, right: W
TCFuture<int> d11(CS *_p, int _n) { CS s; CH h; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p; p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); h.f_Block(); co_return 0; } // C member only
TCFuture<int> d12(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p; p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); } h.f_Block(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d13(CS *_p, int _n) { CS s; CH h; auto f = [&]() { NMib::NStorage::TCSharedPointer<CS> q; CPar p; p.m_g = [&, q] { s.f_Set(q->m_n); }; h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // C with an owner by copy
TCFuture<int> d14(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p; p.m_g = [&] { s.f_Set(1); }; h.f_Add(p); }; f(); h.f_Block(); co_return 0; } // C? to const, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d15(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p = fs_L(1, [&] { s.f_Set(1); }); h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // C by a call only
TCFuture<int> d16(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { CPar p = fs_L(1, [&] { s.f_Set(1); }); h.f_AddC(p); }; f(); } h.f_Block(); co_return 0; } // known, right: W by a call only
TCFuture<int> d17(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p = fs_L(1, FF()); p.m_g = [&] { s.f_Set(1); }; h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // known, right: C a member of what a call gave
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d18(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { CPar p = fs_L(1, FF()); p.m_g = [&] { s.f_Set(1); }; h.f_AddC(p); }; f(); } h.f_Block(); co_return 0; } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d19(CS *_p, int _n) { CH h; { NMib::NStorage::TCSharedPointer<FF> q; { CS s; *q = [&] { s.f_Set(1); }; auto f = [&]() { CPar p; p.m_g = [q] { (*q)(); }; h.f_AddC(p); }; f(); } } h.f_Block(); co_return 0; } // W through what a shared owner owns
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NDPP { using FF = TFP<void ()>; template <typename T> using TV = TVP<T>; struct COpt { COpt(); COpt(int); ~COpt(); FF m_fCheck; int m_n = 0; }; TV<int> fg_Find(DMibReturnsPart() COpt const &_o); CS fs_Man(int _n, DMibReturnsPart() FF const &_f, int *_p = nullptr); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; CPar fs_L(int _n, DMibReturnsPart() FF const &_f); struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void *f_AddR(RP CPar const &_p); void f_Block(); };
// CHECK-MESSAGES: :[[@LINE-1]]:252: warning: '_f' is declared to be what 'fs_Man' returns a part of (DMibReturnsPart), but 'fs_Man' returns {{.*}}
TCFuture<int> d01(CS *_p, int _n) { TAc<int> p(1); co_await (CDB() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in DMibRunsGivenFunctionBeforeCompletion
TCFuture<int> d02(CS *_p, int _n) { TAc<int> p(1); co_await (CDB() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // known, right: C options in DMibRunsGivenFunctionBeforeCompletion
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'q' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d03(CS *_p, int _n) { TAc<int> p(1); co_await (CDC() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in DMibRunsToCompletion
TCFuture<int> d04(CS *_p, int _n) { TAc<int> p(1); co_await (CDC() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // C options in DMibRunsToCompletion
TCFuture<int> d05(CS *_p, int _n) { TAc<int> p(1); co_await (CDI() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in DMibRunsGivenFunctionInPlace
TCFuture<int> d06(CS *_p, int _n) { TAc<int> p(1); co_await (CDI() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // known, right: C options in DMibRunsGivenFunctionInPlace
// CHECK-MESSAGES: :[[@LINE-1]]:126: warning: 'q' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d07(CS *_p, int _n) { TAc<int> p(1); co_await (CDN() / [n = _n, q = p]() { auto m = fs_Man(n, [&] { fg_Chk(q); }); return m.f_Get(); }); co_return 0; } // C manifest in undeclared
TCFuture<int> d08(CS *_p, int _n) { TAc<int> p(1); co_await (CDN() / [n = _n, q = p]() { COpt o{n}; o.m_n = 1; o.m_fCheck = [&] { fg_Chk(q); }; for (auto &x : fg_Find(o)) (void)x; return 1; }); co_return 0; } // C options in undeclared
TCFuture<int> d09(CS *_p, int _n) { CS s; CH h; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p = fs_L(1, [&, i] { s.f_Set(i); }); p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); h.f_Block(); co_return 0; } // C a handler around, by a call
TCFuture<int> d10(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p = fs_L(1, [&, i] { s.f_Set(i); }); h.f_AddC(p); } }; f(); } h.f_Block(); co_return 0; } // known, right: W
TCFuture<int> d11(CS *_p, int _n) { CS s; CH h; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p; p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); h.f_Block(); co_return 0; } // C member only
TCFuture<int> d12(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { for (int i = 0; i < 2; ++i) { CPar p; p.m_g = [&, i] { s.f_Set(i); }; h.f_AddC(p); } }; f(); } h.f_Block(); co_return 0; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:115: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d13(CS *_p, int _n) { CS s; CH h; auto f = [&]() { NMib::NStorage::TCSharedPointer<CS> q; CPar p; p.m_g = [&, q] { s.f_Set(q->m_n); }; h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // C with an owner by copy
TCFuture<int> d14(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p; p.m_g = [&] { s.f_Set(1); }; h.f_Add(p); }; f(); h.f_Block(); co_return 0; } // C? to const, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d15(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p = fs_L(1, [&] { s.f_Set(1); }); h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // C by a call only
TCFuture<int> d16(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { CPar p = fs_L(1, [&] { s.f_Set(1); }); h.f_AddC(p); }; f(); } h.f_Block(); co_return 0; } // known, right: W by a call only
TCFuture<int> d17(CS *_p, int _n) { CS s; CH h; auto f = [&]() { CPar p = fs_L(1, FF()); p.m_g = [&] { s.f_Set(1); }; h.f_AddC(p); }; f(); h.f_Block(); co_return 0; } // C a member of what a call gave
TCFuture<int> d18(CS *_p, int _n) { CH h; { CS s; auto f = [&]() { CPar p = fs_L(1, FF()); p.m_g = [&] { s.f_Set(1); }; h.f_AddC(p); }; f(); } h.f_Block(); co_return 0; } // W the same
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
TCFuture<int> d19(CS *_p, int _n) { CH h; { NMib::NStorage::TCSharedPointer<FF> q; { CS s; *q = [&] { s.f_Set(1); }; auto f = [&]() { CPar p; p.m_g = [q] { (*q)(); }; h.f_AddC(p); }; f(); } } h.f_Block(); co_return 0; } // W through what a shared owner owns
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
}
namespace NBPD { using FF = TFP<void ()>; template <typename T> using TV = TVP<T>; struct COpt { FF m_fCheck; int m_n = 0; }; int fg_Find(COpt const &_o); CS fs_Man(int _n, FF const &_f); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void f_Block(); };
void b01(CS *_p, int _n) { CS s; TV<FF> v; v.f_Insert([&] { s.f_Set(1); }); for (auto &f : v) f(); } // C vector
void b02(CS *_p, int _n) { TV<FF> v; { CS s; v.f_Insert([&] { s.f_Set(1); }); } for (auto &f : v) f(); } // W vector
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b03(CS *_p, int _n) { CS s; TV<FF> v; v.f_Insert(); for (auto &f : v) f = [&] { s.f_Set(1); }; for (auto &f : v) f(); } // C element (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b04(CS *_p, int _n) { TV<FF> v; v.f_Insert(); { CS s; for (auto &f : v) f = [&] { s.f_Set(1); }; } for (auto &f : v) f(); } // W element
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b05(CS *_p, int _n) { CS s; COpt o; o.m_fCheck = [&] { s.f_Set(1); }; fg_Find(o); } // known, right: C member
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b06(CS *_p, int _n) { COpt o; { CS s; o.m_fCheck = [&] { s.f_Set(1); }; } fg_Find(o); } // W member
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b07(CS *_p, int _n) { CS s; auto &r = s; TV<FF> v; v.f_Insert([&] { r.f_Set(1); }); for (auto &f : v) f(); } // C a reference
void b08(CS *_p, int _n) { CS s; auto &r = s.f_Me(); TV<FF> v; v.f_Insert([&] { r.f_Set(1); }); for (auto &f : v) f(); } // known, right: C a reference given back
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 's' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void b09(CS *_p, int _n) { CS s; auto m = fs_Man(1, [&] { s.f_Set(1); }); } // C? to const
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b10(CS *_p, int _n) { CS s; FF f; f = [&] { s.f_Set(1); }; f(); } // C a function object
void b11(CS *_p, int _n) { FF f; { CS s; f = [&] { s.f_Set(1); }; } f(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 's' ends with its scope, but what refers to it is kept here in 'f', which is declared in a scop{{.*}}
void b12(CS *_p, int _n) { CS s; CH h; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_AddC(p); h.f_Block(); } // C handler (reported, known false until a destructor's body is asked: R211)
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b13(CS *_p, int _n) { CS *p = _p; TV<FF> v; v.f_Insert([&p, _n] { p->f_Set(_n); }); for (auto &f : v) f(); } // C pointer
}
namespace NBPL { using FF = TFP<void ()>; template <typename T> using TV = TVP<T>; struct COpt { FF m_fCheck; int m_n = 0; }; int fg_Find(COpt const &_o); CS fs_Man(int _n, FF const &_f); struct CPar { CPar(); CPar(CPar const &); ~CPar(); FF m_f; FF m_g; }; struct CH { CH(); ~CH(); void *f_Add(CPar const &_p); void *f_AddC(KC CPar const &_p); void f_Block(); };
void b01(CS *_p, int _n) { auto l = [&] { CS s; TV<FF> v; v.f_Insert([&] { s.f_Set(1); }); for (auto &f : v) f(); }; l(); } // C vector
void b02(CS *_p, int _n) { auto l = [&] { TV<FF> v; { CS s; v.f_Insert([&] { s.f_Set(1); }); } for (auto &f : v) f(); }; l(); } // W vector
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b03(CS *_p, int _n) { auto l = [&] { CS s; TV<FF> v; v.f_Insert(); for (auto &f : v) f = [&] { s.f_Set(1); }; for (auto &f : v) f(); }; l(); } // C element (reported as on the pushed head until 7.2.1g: R248)
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b04(CS *_p, int _n) { auto l = [&] { TV<FF> v; v.f_Insert(); { CS s; for (auto &f : v) f = [&] { s.f_Set(1); }; } for (auto &f : v) f(); }; l(); } // W element
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b05(CS *_p, int _n) { auto l = [&] { CS s; COpt o; o.m_fCheck = [&] { s.f_Set(1); }; fg_Find(o); }; l(); } // known, right: C member
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b06(CS *_p, int _n) { auto l = [&] { COpt o; { CS s; o.m_fCheck = [&] { s.f_Set(1); }; } fg_Find(o); }; l(); } // W member
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b07(CS *_p, int _n) { auto l = [&] { CS s; auto &r = s; TV<FF> v; v.f_Insert([&] { r.f_Set(1); }); for (auto &f : v) f(); }; l(); } // C a reference
void b08(CS *_p, int _n) { auto l = [&] { CS s; auto &r = s.f_Me(); TV<FF> v; v.f_Insert([&] { r.f_Set(1); }); for (auto &f : v) f(); }; l(); } // known, right: C a reference given back
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 's' ends with its scope, but what a call gives back of it by its declaration (a parameter decla{{.*}}
void b09(CS *_p, int _n) { auto l = [&] { CS s; auto m = fs_Man(1, [&] { s.f_Set(1); }); }; l(); } // C? to const
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a{{.*}}
void b10(CS *_p, int _n) { auto l = [&] { CS s; FF f; f = [&] { s.f_Set(1); }; f(); }; l(); } // C a function object
void b11(CS *_p, int _n) { auto l = [&] { FF f; { CS s; f = [&] { s.f_Set(1); }; } f(); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 's' ends with its scope, but what refers to it is kept here in 'f', which is declared in a scop{{.*}}
void b12(CS *_p, int _n) { auto l = [&] { CS s; CH h; CPar p; p.m_f = [&] { s.f_Set(1); }; h.f_AddC(p); h.f_Block(); }; l(); } // C handler (reported, known false until a destructor's body is asked: R211)
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 's' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that c{{.*}}
void b13(CS *_p, int _n) { auto l = [&] { CS *p = _p; TV<FF> v; v.f_Insert([&p, _n] { p->f_Set(_n); }); for (auto &f : v) f(); }; l(); } // C pointer
}
