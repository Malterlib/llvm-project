// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// The object of a function that has a word of its entries, followed in its own body as a parameter that is declared to keep its entries is followed (R363), and what is done to it judged as from outside (R358). Where it goes isn't reported there. The lists name the functions of a container's own class only. W: reported; C: clean; "row": silent, and known.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#ifndef DMibUnverified
#define DMibUnverified [[clang::annotate("malterlib-unverified")]]
#endif
#define KEEPS DMibKeepsEntries
#define ADDS DMibAddsEntry
#define REM DMibRemovesEntries
#define GIVES DMibGivesEntry
struct CE { int m_V; }; using CM = TCMap<int, CE>; bool fg_B(); namespace NMib { template <typename T> T &&fg_Move(T &_v); } using NMib::fg_Move; void fg_X(CM &_m);
struct CW : CM { int m_n; void f_S() { f_Clear(); } void f_D(); KEEPS void f_K(); int f_C() const; CW *f_PtS() { return this; } CW *f_PtD(); CW &f_RefS() { return *this; } CW &f_RefD(); CW *f_CpS() const { return const_cast<CW *>(this); } CW *f_CpD() const; CW &operator = (int); CW &operator ++ (); operator bool (); virtual void f_V(); KEEPS virtual void f_VK(); void f_Ex(this CW &_s); template <typename F> void f_Run(DMibRunsGivenFunctionInPlace F &&_f); ~CW();
	KEEPS void a01() { this->f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a01' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a02() { (*this).f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a02' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a03() { auto &r = *this; r.f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'a03' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a04() { auto *p = this; p->f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'a04' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a05() { CW *p; p = this; p->f_Clear(); } // W a pointer that is set later
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'a05' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a06() { [this] { f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'a06' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a07() { [&] { f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'a07' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a08() { [t = this] { t->f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'a08' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a09() { [*this]() mutable { f_D(); f_Clear(); }(); } // C a copy
	KEEPS void a10() { auto f = [this] { f_D(); }; f(); } // W a local closure that is called
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'a10' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a11() { (fg_B() ? this : this)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a11' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a12() { (0, this)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a12' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a13() { f_PtS()->f_Clear(); } // W given by a function, in sight
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a13' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_PtS', which it calls on it here, isn't {{.*}}
	KEEPS void a14() { f_PtD()->f_Clear(); } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a14' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_PtD', which it calls on it here, isn't {{.*}}
	KEEPS void a15() { f_RefS().f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a15' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_RefS', which it calls on it here, isn't{{.*}}
	KEEPS void a16() { f_RefD().f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a16' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_RefD', which it calls on it here, isn't{{.*}}
	KEEPS void a17() { f_CpS()->f_Clear(); } // W by a const function, in sight
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a17' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a18() { f_CpD()->f_Clear(); } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a18' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a19() { *this = CW(); } // W assigned whole
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a19' is declared DMibKeepsEntries, but its object is assigned here, which replaces its entries (names rule N1e) [malterlib-actor-phase]
	KEEPS void a20() { CM::operator = (CM()); } // W the container's assignment
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a20' is declared DMibKeepsEntries, but its object is assigned here, which replaces its entries (names rule N1e) [malterlib-actor-phase]
	KEEPS void a21() { this->~CW(); } // W ended
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a21' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	KEEPS void a22() { *this = 1; } // W an undeclared operator
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a22' is declared DMibKeepsEntries, but its object is assigned here, which replaces its entries (names rule N1e) [malterlib-actor-phase]
	KEEPS void a23() { ++*this; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a23' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator++', which it calls on it here, i{{.*}}
	KEEPS void a24() { if (*this) m_n = 1; } // W a conversion
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: 'a24' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator bool', which it calls on it here{{.*}}
	KEEPS void a25() { f_V(); } // W a virtual one
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a25' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_V', which it calls on it here, isn't de{{.*}}
	KEEPS void a26() { f_VK(); f_K(); m_n = f_C(); } // C
	KEEPS void a27() { f_Ex(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a27' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Ex', which it calls on it here, isn't d{{.*}}
	KEEPS void a28(this CW &_s) { _s.f_D(); } // W an explicit object
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'a28' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a29() { f_Run([&] { f_Clear(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a29' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Run', which it calls on it here, isn't {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:33: warning: 'a29' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a30() { CM &m = *this; m.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'a30' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a31() { static_cast<CM *>(this)->f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a31' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a32() { void (CW::*p)() = &CW::f_D; (this->*p)(); } // C row: a pointer to a member function
	KEEPS void a33() { if constexpr (false) f_Clear(); } // C
	KEEPS void a34() { fg_X(*this); } // C row: given to a function
	KEEPS void a35(CW &_o) { _o = CW(); } // C another object
	KEEPS void a36() { CW w; w.f_Clear(); w.f_D(); } // C a local
	ADDS void a37() { (*this)[1]; f_K(); } // C
	ADDS void a38() { f_S(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'a38' is declared DMibAddsEntry, which its callers take to keep the entries of its object, but 'f_S', which it calls on it here, isn't decla{{.*}}
	GIVES CE *a39() { f_D(); return nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'a39' is declared DMibGivesEntry, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't decl{{.*}}
	KEEPS void a40() { CW *p = this; CW w; p = &w; p->f_D(); } // C a name of another by then
	KEEPS void a41() { for (auto &e : *this) e.m_V = 1; } // C the container's own begin and end
	KEEPS void a42(int _n = 1) { while (fg_B()) f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'a42' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS int a43() { return f_FindEqual(1) ? 1 : 0; } // C
	KEEPS void a44() { this->operator ++(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a44' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator++', which it calls on it here, i{{.*}}
	KEEPS void a45() { auto r = &*this; (*r).f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'a45' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void a46() { CW w; auto &r = fg_B() ? w : *this; r.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'a46' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void a47() { delete this; } // W deleted
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'a47' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	REM void a48() { f_D(); *this = CW(); } // C
};
struct CI { KEEPS virtual void f_E(); virtual void f_F(); }; struct CX : CM, CI { void f_E() override { f_Clear(); } // C row: an override without the word
	KEEPS void f_F() override { f_Clear(); } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: 'f_F' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
struct CSt { KEEPS static void fs(CM &_m); void f_D(); KEEPS CSt(int) { f_D(); } }; // W a constructor
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'CSt' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
template <typename T> struct TCI : TCMap<int, T> { void f_H(); template <typename U> KEEPS void f_T(U) { f_H(); } }; template void TCI<CE>::f_T<int>(int); // W a member template
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'f_T' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_H', which it calls on it here, isn't de{{.*}}
struct CD : CM { CE *begin() { f_Clear(); return nullptr; } CE *end();
	KEEPS void in1() { for (auto &e : *this) e.m_V = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'in1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'begin', which it calls on it here, isn't {{.*}}
	KEEPS void in2() { begin(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'in2' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'begin', which it calls on it here, isn't {{.*}}
};
struct CF : CM { int f_X();
	KEEPS void in3() { for (auto &e : *this) e.m_V = 1; } // C
};
void b1(KEEPS CD &_d) { for (auto &e : _d) e.m_V = 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'begin' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void b2(KEEPS CD &_d) { _d.begin(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'begin' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void b3(KEEPS CD &_d) { for (auto &e : _d) { } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'begin' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void b4(KEEPS CD &_d) { auto &&r = _d; r.begin(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'begin' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
void b5(KEEPS CF &_d) { for (auto &e : _d) e.m_V = 1; } // C
void b6(KEEPS CD &_d) { auto p = _d.begin(); auto q = _d.end(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'begin' isn't declared to keep entries (DMibAddsEntry, DMibGives{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:55: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'end' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
struct CIc { void f_D(); CIc(); KEEPS CIc(int) { f_D(); } }; struct CXc : CM, CIc { using CIc::CIc; }; // W inherited constructor: in its body
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'CIc' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
void b7() { CXc x(1); } // C
struct CNd : TCMap<int, CNd> { GIVES CNd *f_Fst(); CNd *f_Any(); void f_D();
	KEEPS void e1() { f_Fst()->f_D(); } // C an entry, declared so
	KEEPS void e2() { f_Any()->f_D(); } // W by the type
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'e2' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Any', which it calls on it here, isn't d{{.*}}
};
struct COth { int m_q; }; struct CY : CM { void f_D(); CY &f_Me(); CY f_Copy(); KEEPS CY f_CopyK(); KEEPS CY &f_MeK(); int f_Fn(void (*_f)()); COth &f_Oth(); CM &f_Base(); CY *f_It(int = 0) const; CY const &f_C();
	KEEPS void in4() { f_Copy().f_Clear(); } // W only by f_Copy itself, which declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'in4' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Copy', which it calls on it here, isn't{{.*}}
	KEEPS void inD() { f_CopyK().f_Clear(); } // C a copy
	KEEPS void in5() { static_cast<CY &&>(*this).f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'in5' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void in6() { f_Me().f_Me().f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'in6' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Me', which it calls on it here, isn't d{{.*}}
	KEEPS void in7() { [*this]() mutable { [this] { f_D(); }(); }(); } // C a copy of its own
	KEEPS void in8() { [s = *this]() mutable { s.f_D(); }(); } // C
	KEEPS void in9() { auto &r = *this; [*this, &r]() mutable { r.f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'in9' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void inA() { CY *p = p; p->f_D(); } // C it names itself: not told
	KEEPS void inB() { CY w; (fg_B() ? w : *this).f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: 'inB' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void inC() { CY w, v; (fg_B() ? w : v).f_D(); } // C
	KEEPS void inN() { fg_Move(*this).f_D(); } // W through a move function
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'inN' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't de{{.*}}
	KEEPS void inE() { f_MeK().f_K(); } KEEPS void f_K(); // C
	KEEPS void inF() { f_MeK().f_Clear(); } // W by the type of what it gives
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'inF' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void inG() { f_Fn(nullptr); } // W given a function
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'inG' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Fn', which it calls on it here, isn't d{{.*}}
	KEEPS void inH() { f_Oth(); } // W it gives a reference to another class
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'inH' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Oth', which it calls on it here, isn't {{.*}}
	KEEPS void inI() { f_Base(); } // W to a base
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'inI' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Base', which it calls on it here, isn't{{.*}}
	KEEPS void inJ() { f_It(); } // C const
	KEEPS void inK() { f_It()->f_Clear(); } // W by what a const one gives
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'inK' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two dec{{.*}}
	KEEPS void inL() { f_C(); f_FindEqual(1); f_GetIterator(); } // W by f_C only
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: 'inL' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_C', which it calls on it here, isn't de{{.*}}
	KEEPS void inM() { f_FindEqual(1); f_GetIterator(); begin(); } // C the container's own
};
struct CIt : CM { CIterator f_GetIterator() { f_Clear(); return CM::f_GetIterator(); } CE *f_FindEqual(int) { f_Clear(); return nullptr; } KEEPS CE *f_FindSmallest();
	KEEPS void n1() { f_GetIterator(); } // W a name of the lists, of a derived class
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'n1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_GetIterator', which it calls on it here,{{.*}}
	KEEPS void n2() { f_FindEqual(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'n2' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_FindEqual', which it calls on it here, i{{.*}}
	KEEPS void n3() { CM::f_GetIterator(); CM::f_FindEqual(1); f_FindSmallest(); } // C
};
void c1(KEEPS CIt &_d) { _d.f_GetIterator(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_GetIterator' isn't declared to keep entries (DMibAddsEntry, D{{.*}}
void c2(KEEPS CIt &_d) { _d.f_FindEqual(1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_FindEqual' isn't declared to keep entries (DMibAddsEntry, DMi{{.*}}
void c3(KEEPS CIt &_d) { _d.CM::f_GetIterator(); _d.CM::f_FindEqual(1); _d.f_FindSmallest(); } // C
struct CO1 { void f_Clear(); void f_Remove(int); }; struct CO2 : CM, CO1 { using CM::f_Clear; using CM::f_Remove; };
void c4(KEEPS CO2 &_d) { _d.CO1::f_Clear(); } // W a base that is no container: it declares nothing
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_Clear' isn't declared to keep entries (DMibAddsEntry, DMibGiv{{.*}}
void c5(KEEPS CO2 &_d) { _d.CM::f_Clear(); } // W the container's
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_d' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Clear' here (names rule N1a) [ma{{.*}}
// An explicit object: what a function without a word does, what removes by its name, and what another declares.
struct CEx : CM { void f_D(); REM void f_Lose(); ADDS void f_Add();
	KEEPS void x1(this CEx &_s) { _s.f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'x1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void x2(this CEx &_s) { _s.f_Clear(); } // W by its name
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'x2' is declared DMibKeepsEntries, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two decl{{.*}}
	KEEPS void x3(this CEx &_s) { _s.f_Lose(); _s.f_Add(); } // W by its word
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'x3' is declared DMibKeepsEntries, but its object loses entries by 'f_Lose' here, which is declared DMibRemovesEntries; one of the two decla{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:45: warning: 'x3' is declared DMibKeepsEntries, but its object can get one more entry by 'f_Add' here; declare it DMibAddsEntry (names rule N1a) [malterl{{.*}}
	KEEPS void x4(this CEx _s) { _s.f_Clear(); _s.f_D(); } // C a copy
	KEEPS void x5(this CEx &_s) { auto *p = &_s; [&] { _s.f_D(); }(); } // W in a closure
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'x5' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void x6(this CEx &_s) { auto *p = &_s; [p] { p->f_D(); }(); } // W by a local
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'x6' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
};
// What only gives the object on, in a part of a local (an iterator), or gives all of it away.
struct CItr { CM *m_pOf; int m_n; }; struct CDes { CDes(CM &&_m); };
struct CGv : CM { void f_D();
	GIVES CItr f_I1() { CItr r; r.m_pOf = this; r.m_n = 1; return r; } // C
	GIVES CItr f_I2() { CItr r; r.m_pOf = this; r.m_pOf->f_Clear(); return r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'f_I2' is declared DMibGivesEntry, but its object loses entries by 'f_Clear' here, which is declared DMibRemovesEntries; one of the two decl{{.*}}
	GIVES CItr f_I3() { CItr r{this, 1}; return r; } // C
	GIVES CDes f_I4() && { return {static_cast<CM &&>(*this)}; } // W given away, by its declaration to one that gives an entry
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'f_I4' is declared DMibGivesEntry, but its object is moved from here (names rule N1e) [malterlib-actor-phase]
	REM CDes f_IA() && { return {static_cast<CM &&>(*this)}; } // C
	GIVES CDes f_I5() { return {static_cast<CM &&>(*this)}; } // W moved from
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: 'f_I5' is declared DMibGivesEntry, but its object is moved from here (names rule N1e) [malterlib-actor-phase]
	KEEPS void f_I6(this CGv &&_s) { _s.f_D(); } // W an rvalue
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'f_I6' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't d{{.*}}
	KEEPS void f_I7() { CGv *a[2] = {this, nullptr}; a[0]->f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'f_I7' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't d{{.*}}
	KEEPS void f_I8() { CGv *p = this; CGv **q = &p; (*q)->f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'f_I8' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't d{{.*}}
	KEEPS void f_I9() { CGv *p = this; CGv **q = &p; (*q)->f_FindEqual(1); } // C
};
// A list entry is a declaration: a function of a container's own class that the lists name is held to it in its own body.
template <typename T> struct DMibEntryContainer(T) TCLs { T *mp_p; REM void f_Clear(); void f_Und(); struct CIterator { }; KEEPS void f_K();
	T *begin() { f_Clear(); return mp_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'begin' is named by the options' lists as a function that keeps the entries, but its object loses entries by 'f_Clear' here, which is declar{{.*}}
	T *end() { f_Und(); return mp_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'end' is named by the options' lists as a function that keeps the entries, which its callers take to keep the entries of its object, but 'f_{{.*}}
	CIterator f_GetIterator() { f_K(); return {}; } // C
	DMibUnverified CIterator f_GetIteratorX() { f_Clear(); return {}; } // C
	T const *f_GetIteratorC() const { return mp_p; } // C
	T *f_GetIteratorD() && { f_Clear(); return mp_p; } // C on an rvalue it isn't believed: each call is reported
}; template struct TCLs<CE>;
void c6(KEEPS TCLs<CE> &_l) { _l.begin(); _l.f_GetIterator(); } // C believed
// A function that gives back what it is given, in a loop, read in a closure.
struct CLp; CLp *fg_P(CLp *_p); CLp *fg_Q(CLp *_p, CLp *_q);
struct CLp : CM { void f_D(); CLp *f_N();
	KEEPS void l1() { CLp *p = this; while (fg_B()) p = fg_P(p); [&] { p->f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'l1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void a2() { CLp *p = this; CLp *q = p; while (fg_B()) { p = fg_Q(p, q); q = fg_Q(q, p); } [&] { q->f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'a2' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void a3() { CLp *p = this; while (fg_B()) p = p->f_N(); [p] { p->f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'a3' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_N', which it calls on it here, isn't dec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:70: warning: 'a3' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void a4() { CLp w; CLp *p = &w; while (fg_B()) p = fg_P(p); [&] { p->f_D(); }(); } // C
	KEEPS void a5() { [&] { fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, fg_Q(this, this))))))))))))))))))))))))->f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'a5' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void a6() { auto p = fg_P(this); [p] { p->f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'a6' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void a7() { CLp w; auto p = fg_P(&w); [p] { p->f_D(); }(); } // C
};
void l8(KEEPS CLp *_p) { CLp *p = _p; while (fg_B()) p = fg_P(p); [&] { p->f_D(); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), which says too that nothing an entry holds is copied or moved out, b{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:63: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but it is given here by non-const reference or pointer to 'fg_P', wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:73: warning: '_p' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_D' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// Named in a root of its own.
struct CSl : CM { void f_D(); CSl *m_p = [this] { f_D(); return this; }();
	KEEPS void s1() { static CSl *p = [this] { return this; }(); static int n = ([this] { return this; }()->f_D(), 1); } // W the second
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 's1' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void s2(CSl *_p = nullptr) { auto f = [](CSl *_q) { return _q; }; f(this)->f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 's2' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
	KEEPS void s3() { auto f = [this](auto &&_g) -> CSl & { _g(); return *this; }; f([this] { f_D(); }).f_D(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 's3' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 's3' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn't dec{{.*}}
};
// Ended with a trivial destructor; and what a call on the object gives, which isn't followed in the body.
struct CTr : CM { int m_n; struct CIw { CTr *m_p; void f_Clear(); }; GIVES CIw f_View();
	KEEPS void t1() { delete this; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 't1' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	KEEPS void t2(CTr *_p) { delete _p; } // C another
	KEEPS void t3() { f_GetIterator().f_Remove(); } // C row: by an iterator of it
	KEEPS void t4() { f_View().f_Clear(); } // C row: by a view of it
	KEEPS void t5() { delete f_FindEqual(1); } // C row: an entry of it ended
};
void t6(KEEPS CTr &_t) { _t.f_GetIterator().f_Remove(); } // W from outside
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: '_t' is declared to keep its entries where they are (DMibKeepsEntries), but it loses or moves entries by 'f_Remove' here (names rule N1a) [m{{.*}}
