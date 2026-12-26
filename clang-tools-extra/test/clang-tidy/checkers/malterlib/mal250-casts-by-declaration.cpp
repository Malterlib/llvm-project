// The const of a collection taken away (names rule N1f, 5.1.8): by a cast, and by giving it to what is declared to take it away (DMibCastsAwayConst), which is the same thing, whether its
// body is in sight (SEEN) or not (R421 (d)). A local reference declared DMibCastsAwayConst says at the site that it is meant.
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -Wno-everything -DSEEN -I %S/Inputs 2>&1 | FileCheck %s --implicit-check-not='{{warning|error}}:'
#include "malterlib-async-destroy.h"
#include "malterlib-actor-phase.h"
#ifdef SEEN
#define BODY(...) { __VA_ARGS__ }
#else
#define BODY(...) ;
#endif
#define DMibCastsAwayConst_ [[clang::annotate("malterlib-casts-away-const")]]
using CM = TCMap<int, int>;
template <typename T> T &fg_Unconst(T &_o); template <typename T> T &fg_Unconst(DMibReturnsPart() DMibCastsAwayConst_ T const &_o) BODY(return const_cast<T &>(_o);) template <typename T> T *fg_UnconstP(DMibReturnsPart() DMibCastsAwayConst_ T const *_p);
template <typename T> void fg_Clear(DMibCastsAwayConst_ T const &_o); template <typename T> void fg_ClearP(DMibCastsAwayConst_ T const *_p); template <typename T> void fg_Read(T const &_o); template <typename T> void fg_Take(T &&_o); template <typename F> void fg_Run(F &&_f) { _f(1); }
struct CRef { CM const &f_List() const; CM const *f_ListP() const; int const &f_Int() const; CM &f_Own(); };
// wrong: cast away, by a cast and by what is declared to
void f_a1(CRef const &_R) { const_cast<CM &>(_R.f_List()).f_Clear(); }
// CHECK: :[[@LINE-1]]:29: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f) [malterlib-actor-phase]
void f_a2(CRef const &_R) { fg_Unconst(_R.f_List()).f_Clear(); }
// CHECK: :[[@LINE-1]]:40: warning: the const of a collection is taken away here by 'fg_Unconst', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_a3(CRef const &_R, CM const &_o) { fg_Unconst(_R.f_List()) = _o; }
// CHECK: :[[@LINE-1]]:54: warning: the const of a collection is taken away here by 'fg_Unconst', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_a4(CRef const &_R) { fg_Take(static_cast<CM &&>(fg_Unconst(_R.f_List()))); }
// CHECK: :[[@LINE-1]]:67: warning: the const of a collection is taken away here by 'fg_Unconst', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_a5(CRef const &_R) { fg_Clear(_R.f_List()); }
// CHECK: :[[@LINE-1]]:38: warning: the const of a collection is taken away here by 'fg_Clear', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_a6(CRef const &_R) { fg_UnconstP(_R.f_ListP())->f_Clear(); }
// CHECK: :[[@LINE-1]]:41: warning: the const of a collection is taken away here by 'fg_UnconstP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_a7(CRef const &_R) { auto &r = _R.f_List(); fg_Unconst(r).f_Clear(); }
// CHECK: :[[@LINE-1]]:63: warning: the const of a collection is taken away here by 'fg_Unconst', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_a8(CRef const &_R) { fg_Run([&](int) { fg_Unconst(_R.f_List()).f_Clear(); }); }
// CHECK: :[[@LINE-1]]:58: warning: the const of a collection is taken away here by 'fg_Unconst', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
template <typename T> void f_a9(CRef const &_R) { fg_Unconst(_R.f_List()).f_Clear(); } template void f_a9<int>(CRef const &);
// CHECK: :[[@LINE-1]]:62: warning: the const of a collection is taken away here by 'fg_Unconst', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
// right: declared at the site, by a local reference
void f_b1(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); const_cast<CM &>(r).f_Clear(); }
void f_b2(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_Unconst(r).f_Clear(); }
void f_b3(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_Clear(r); }
void f_b4(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_Run([&](int) { fg_Unconst(r).f_Clear(); }); }
void f_b8(CRef const &_R) { DMibCastsAwayConst_ auto &r = *_R.f_ListP(); fg_UnconstP(&r)->f_Clear(); }
void f_b9(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); const_cast<CM *>(&r)->f_Clear(); }
struct CTakes { CTakes(DMibCastsAwayConst_ CM const &_o); }; void f_b10(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); CTakes t(r); }
template <typename T> struct [[clang::annotate("malterlib-entry-container", "T")]] TCOwn { void f_Clear(); DMibCastsAwayConst_ void f_Steal() const; }; struct CRefO { TCOwn<int> const &f_L() const; };
void f_b11(CRefO const &_R) { DMibCastsAwayConst_ auto &r = _R.f_L(); r.f_Steal(); }
template <typename T> void f_b12(T const &_R) { DMibCastsAwayConst_ auto &r = _R.f_L(); r.f_Steal(); } template void f_b12<CRefO>(CRefO const &);
void f_b13(DMibCastsAwayConst_ CM const &_o, DMibCastsAwayConst_ CM const *_p) { fg_ClearP(&_o); fg_Clear(*_p); fg_Run([&](int) { fg_Clear(_o); }); }
// right: no const is taken away, or not of a collection
void f_b5(CRef &_R) { fg_Unconst(_R.f_Own()).f_Clear(); }
int &f_b6(CRef const &_R) { return fg_Unconst(_R.f_Int()); }
void f_b7(CRef const &_R) { fg_Read(_R.f_List()); }
// wrong: another reference than the one declared, what is bound to it, a pointer, which can point elsewhere, and a value
void f_c1(CRef const &_R, CRef const &_O) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_Unconst(r).f_Clear(); fg_Unconst(_O.f_List()).f_Clear(); }
// CHECK: :[[@LINE-1]]:124: warning: the const of a collection is taken away here by 'fg_Unconst', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_c2(CRef const &_R, CRef const &_O) { DMibCastsAwayConst_ auto &r = _R.f_List(); const_cast<CM &>(r).f_Clear(); const_cast<CM &>(_O.f_List()).f_Clear(); }
// CHECK: :[[@LINE-1]]:119: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f) [malterlib-actor-phase]
void f_c3(CRef const &_R, CRef const &_O) { DMibCastsAwayConst_ auto *p = _R.f_ListP(); p = _O.f_ListP(); const_cast<CM &>(*p).f_Clear(); }
// CHECK: :[[@LINE-1]]:107: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f) [malterlib-actor-phase]
void f_c4(CRef const &_R) { DMibCastsAwayConst_ CM const r = _R.f_List(); fg_Unconst(r).f_Clear(); }
// CHECK: :[[@LINE-1]]:86: warning: the const of a collection is taken away here by 'fg_Unconst', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_c5(CRef const &_R, CRef const &_O) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_UnconstP(&r)->f_Clear(); fg_UnconstP(&_O.f_List())->f_Clear(); }
// CHECK: :[[@LINE-1]]:128: warning: the const of a collection is taken away here by 'fg_UnconstP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_c6(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_UnconstP(&r)->f_Clear(); auto *q = &r; fg_UnconstP(q)->f_Clear(); }
// CHECK: :[[@LINE-1]]:126: warning: the const of a collection is taken away here by 'fg_UnconstP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_c7(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_UnconstP(&r + 1)->f_Clear(); }
// CHECK: :[[@LINE-1]]:55: warning: 'r' is declared DMibCastsAwayConst, but nothing here takes its const away; take the word off (names rule N1f) [malterlib-actor-phase]
// CHECK: :[[@LINE-2]]:84: warning: the const of a collection is taken away here by 'fg_UnconstP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_c8(CRef const &_R) { DMibCastsAwayConst_ auto *q = _R.f_ListP(); fg_UnconstP(q)->f_Clear(); }
// CHECK: :[[@LINE-1]]:85: warning: the const of a collection is taken away here by 'fg_UnconstP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
// right: a parameter that is declared so: the function's contract, and its calls are judged
void f_g1(DMibCastsAwayConst_ CM const *_p) { fg_ClearP(_p); }
void f_g2(DMibCastsAwayConst_ CM const &_o) { fg_Clear(_o); }
template <typename T> void f_g3(DMibCastsAwayConst_ T const *_p) { fg_ClearP(_p); } template void f_g3<CM>(CM const *);
void f_g4(CRef const &_R) { f_g1(_R.f_ListP()); f_g2(_R.f_List()); f_g3(_R.f_ListP()); }
// CHECK: :[[@LINE-1]]:34: warning: the const of a collection is taken away here by 'f_g1', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
// CHECK: :[[@LINE-2]]:54: warning: the const of a collection is taken away here by 'f_g2', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
// CHECK: :[[@LINE-3]]:73: warning: the const of a collection is taken away here by 'f_g3', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
// wrong: a parameter that is not declared so, another one, a pointer that is given another value or can be, and what is reached from it
void f_h1(CM const *_p) { fg_ClearP(_p); }
// CHECK: :[[@LINE-1]]:37: warning: the const of a collection is taken away here by 'fg_ClearP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_h2(DMibCastsAwayConst_ CM const &_o, CM const &_q) { fg_Clear(_o); fg_Clear(_q); }
// CHECK: :[[@LINE-1]]:84: warning: the const of a collection is taken away here by 'fg_Clear', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_h3(DMibCastsAwayConst_ CM const *_p, CRef const &_R) { _p = _R.f_ListP(); fg_ClearP(_p); }
// CHECK: :[[@LINE-1]]:92: warning: the const of a collection is taken away here by 'fg_ClearP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_h4(DMibCastsAwayConst_ CM const *_p) { fg_Take(&_p); fg_ClearP(_p); }
// CHECK: :[[@LINE-1]]:71: warning: the const of a collection is taken away here by 'fg_ClearP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_h5(DMibCastsAwayConst_ CRef const &_R) { fg_Clear(_R.f_List()); }
// CHECK: :[[@LINE-1]]:58: warning: the const of a collection is taken away here by 'fg_Clear', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
// wrong: in generic code, judged in each instantiation and reported once (R432: no exemption for casts)
template <typename T> void f_i1(T const &_R) { fg_Clear(_R.f_List()); } template void f_i1<CRef>(CRef const &); struct CRef2 : CRef { }; template void f_i1<CRef2>(CRef2 const &);
// CHECK: :[[@LINE-1]]:57: warning: the const of a collection is taken away here by 'fg_Clear', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
template <typename T> void f_i2(T const &_R) { const_cast<decltype(_R.f_Own2()) &>(_R.f_List()).f_Clear(); } struct CRef3 : CRef { CM f_Own2() const; }; template void f_i2<CRef3>(CRef3 const &);
// CHECK: :[[@LINE-1]]:48: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f) [malterlib-actor-phase]
template <typename T> void f_i3(T const &_o) { fg_Clear(_o); } template void f_i3<CM>(CM const &);
// CHECK: :[[@LINE-1]]:57: warning: the const of a collection is taken away here by 'fg_Clear', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
// right: the same in an instantiation that has no collection, or that says so
struct CInts { int const &f_List() const; }; template void f_i1<CInts>(CInts const &);
template <typename T> void f_i4(T const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_Clear(r); } template void f_i4<CRef>(CRef const &);
void f_c9(CRef const &_R, CRef const &_O) { CM const *p = _R.f_ListP(); DMibCastsAwayConst_ CM const *&r = p; p = _O.f_ListP(); const_cast<CM *>(r)->f_Clear(); }
// CHECK: :[[@LINE-1]]:129: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f) [malterlib-actor-phase]
void f_c10(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); auto f = [r] { const_cast<CM &>(r).f_Clear(); }; fg_Clear(r); f(); }
// CHECK: :[[@LINE-1]]:88: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f) [malterlib-actor-phase]
void f_c11(CRef const &_R) { CTakes t(_R.f_List()); }
// CHECK: :[[@LINE-1]]:39: warning: the const of a collection is taken away here by 'CTakes', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
void f_c12(DMibCastsAwayConst_ CM const *_p) { fg_Run([_p](int) { fg_ClearP(_p); }); }
// CHECK: :[[@LINE-1]]:77: warning: the const of a collection is taken away here by 'fg_ClearP', which is declared to (DMibCastsAwayConst), through a view the names rule can't follow to its name; take it from a local reference declared DMibCastsAwayConst where that is meant (names rule N1f) [malterlib-actor-phase]
// wrong: the word where nothing takes the const away
void f_d1(CRef const &_R) { DMibCastsAwayConst_ auto &r = _R.f_List(); fg_Read(r); }
// CHECK: :[[@LINE-1]]:55: warning: 'r' is declared DMibCastsAwayConst, but nothing here takes its const away; take the word off (names rule N1f) [malterlib-actor-phase]
// wrong: a name of an actor's collection, whatever the site says
struct CApp : CActor
{
	DMibActorEntries(Destroy) CM mp_M;
	void f_e1() { auto const &r = mp_M; const_cast<CM &>(r).f_Clear(); }
// CHECK: :[[@LINE-1]]:38: warning: 'mp_M' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f) [malterlib-actor-phase]
	void f_e2() { DMibCastsAwayConst_ auto const &r = mp_M; const_cast<CM &>(r).f_Clear(); }
// CHECK: :[[@LINE-1]]:58: warning: 'mp_M' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f) [malterlib-actor-phase]
	void f_e3() { auto const &r = mp_M; fg_Clear(r); }
// CHECK: :[[@LINE-1]]:47: warning: 'mp_M' is declared to lose entries only in Destroy, but the const of a view of it is taken away here by 'fg_Clear', which is declared to (DMibCastsAwayConst) (names rule N1f) [malterlib-actor-phase]
	void f_e4() { fg_Clear(mp_M); }
// CHECK: :[[@LINE-1]]:25: warning: 'mp_M' is declared to lose entries only in Destroy, but the const of a view of it is taken away here by 'fg_Clear', which is declared to (DMibCastsAwayConst) (names rule N1f) [malterlib-actor-phase]
	void f_e6() { DMibCastsAwayConst_ auto const &r = mp_M; fg_UnconstP(&r)->f_Clear(); }
// CHECK: :[[@LINE-1]]:58: warning: 'mp_M' is declared to lose entries only in Destroy, but the const of a view of it is cast away here (names rule N1f) [malterlib-actor-phase]
	void f_e7() { DMibCastsAwayConst_ auto const &r = mp_M; fg_Run([&](int) { const_cast<CM &>(r).f_Clear(); }); }
// CHECK: :[[@LINE-1]]:76: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f) [malterlib-actor-phase]
	void f_e8() { auto const *p = &mp_M; DMibCastsAwayConst_ auto const &r = *p; fg_Run([&](int) { const_cast<CM &>(r).f_Clear(); }); }
// CHECK: :[[@LINE-1]]:97: warning: the const of a collection is cast away here, through a view the names rule can't follow to its name (names rule N1f) [malterlib-actor-phase]
	CM const &f_M() const { return mp_M; }
	void f_e9() { DMibCastsAwayConst_ auto const &r = f_M(); const_cast<CM &>(r).f_Clear(); } // (through an accessor: the explicit opt-out)
	void f_e5() { fg_Read(mp_M); }
};
