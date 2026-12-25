// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// A function with a word is held to it in every shape of its body (R376): what is written of types that aren't told yet, in a
// closure with an `auto` parameter, and what a structured binding calls. Said without being held to it: DMibUnverified. W: reported; C: clean.
#include "malterlib-runs-in-place.h"
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency; using namespace NMib::NContainer;
#define KEEPS DMibKeepsEntries
#define ADDS DMibAddsEntry
#define REM DMibRemovesEntries
#define GIVES DMibGivesEntry
#ifndef DMibUnverified
#define DMibUnverified [[clang::annotate("malterlib-unverified")]]
#endif
struct CE { int m_V; }; using CM = TCMap<int, CE>; bool fg_B(); namespace std { template <typename T> struct remove_reference { using type = T; }; template <typename T> struct remove_reference<T &> { using type = T; }; template <typename T> constexpr typename remove_reference<T>::type &&move(T &&_v) noexcept { return static_cast<typename remove_reference<T>::type &&>(_v); } template <typename T> void swap(T &, T &) noexcept; template <typename T> struct tuple_size; template <unsigned long N, typename T> struct tuple_element; } inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
struct CSb { void f_U(); int m_s; }; struct CW; struct CAg { CM m_M; }; struct CTk { CTk(CM &&_m); CTk(CM const &_m); }; struct CRm { CRm(DMibRemovesEntries CM &_m); }; void fg_Rm(DMibRemovesEntries CM &_m); void fg_By(CM _m); void fg_Rv(CM &&_m); void fg_Vd(void *_p); void fg_Var(...); template <typename... A> void fg_Fw(A &&..._a); template <typename F> void fg_RunIn(DMibRunsGivenFunctionInPlace F &&_f) { _f(); } CW &fg_GiveD(CW &_w); struct CGetW { CW *m_p; CW &operator * () const; CW *operator -> () const; operator CW & () const; };

inline void fg_Df(int _n = 1); void fg_Int(int); template <typename F> void fg_RunG(DMibRunsGivenFunctionInPlace F &&_f) { _f(1); }
struct CW : CM, CSb { CE *begin(); CE *end();  int m_n; CW *m_pO; CSb m_Sb; struct { int a, b; } m_Pr; virtual ~CW(); void f_D(); KEEPS void f_K(); int f_C() const; int f_Cl(); void f_Mv(CW &&_w); void f_Rq() &&; ADDS void f_Ad(); void f_Ex(this CW &_s); template <typename T> void f_Tm(); template <typename T> KEEPS void f_TmK(); CW &operator ++ (); void operator () (int); CE &operator [] (int); struct CP { int f_G(); }; CP *operator -> (); int operator * (); bool operator == (int); bool operator < (CW &); int operator , (int); operator int (); explicit operator long ();
	KEEPS void i_lamgen() { [](auto &r) { r.f_D(); }(*this); } // W in lamgen k
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'i_lamgen' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here, isn{{.*}}
	KEEPS void i_lamgeninc() { [](auto &r) { ++r; }(*this); } // W in lamgeninc k
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'i_lamgeninc' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator++', which it calls on it{{.*}}
	KEEPS void i_lamgenassign() { [](auto &r) { r = CW(); }(*this); } // W in lamgenassign k
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'i_lamgenassign' is declared DMibKeepsEntries, but its object is assigned here, which replaces its entries (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_lamgensub() { [](auto &r) { r[1]; }(*this); } // W in lamgensub k
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'i_lamgensub' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator[]', which it calls on it{{.*}}
	KEEPS void i_lamgendel() { [](auto *p) { delete p; }(this); } // W in lamgendel k
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'i_lamgendel' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_lamgenmove() { [](auto &r) { CW w = std::move(r); }(*this); } // C it is copied: a class with a destructor of its own
	KEEPS void i_lamgenconv() { [](auto &r) { int n = r; }(*this); } // W in lamgenconv k
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'i_lamgenconv' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on{{.*}}
	KEEPS void i_lamgencmp() { [](auto &r) { return r == 1; }(*this); } // W in lamgencmp k
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'i_lamgencmp' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator==', which it calls on it{{.*}}
	KEEPS void i_lamgenrange() { [](auto &r) { for (auto &e : r) e.m_V = 1; }(*this); } // W in lamgenrange k
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'i_lamgenrange' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'begin', which it calls on it he{{.*}}
	KEEPS void i_lamgendtor() { [](auto &r) { r.~CW(); }(*this); } // W in lamgendtor k
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'i_lamgendtor' is declared DMibKeepsEntries, but its object is ended here (names rule N1e) [malterlib-actor-phase]
	KEEPS void i_gr_begin() { [](auto &r) { for (auto &e : r) e.m_V = 1; }(*this); } // W in gr_begin k
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'i_gr_begin' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'begin', which it calls on it here,{{.*}}
	KEEPS void i_gr_call() { [](auto &r) { r(1); }(*this); } // W in gr_call k
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'i_gr_call' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator()', which it calls on it h{{.*}}
	KEEPS void i_gr_arrow() { [](auto &r) { r->f_G(); }(*this); } // W in gr_arrow k
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'i_gr_arrow' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator->', which it calls on it {{.*}}
	KEEPS void i_gr_star() { [](auto &r) { (void)*r; }(*this); } // W in gr_star k
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'i_gr_star' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator*', which it calls on it he{{.*}}
	KEEPS void i_gr_if() { [](auto &r) { if (r) return; }(*this); } // W in gr_if k
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'i_gr_if' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on it h{{.*}}
	KEEPS void i_gr_while() { [](auto &r) { while (r) return; }(*this); } // W in gr_while k
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'i_gr_while' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on i{{.*}}
	KEEPS void i_gr_comma() { [](auto &r) { (void)(r, 1); }(*this); } // W in gr_comma k
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'i_gr_comma' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator,', which it calls on it h{{.*}}
	KEEPS void i_gr_not() { [](auto &r) { return !r; }(*this); } // W in gr_not k
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'i_gr_not' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on it {{.*}}
	KEEPS void i_gr_less() { [](auto &r) { return r < r; }(*this); } // W in gr_less k
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'i_gr_less' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator<', which it calls on it he{{.*}}
	KEEPS void i_gr_init() { [](auto &r) { int n{r}; }(*this); } // W in gr_init k
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'i_gr_init' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on it{{.*}}
	KEEPS void i_gr_arg() { [](auto &r) { fg_Int(r); }(*this); } // W in gr_arg k
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'i_gr_arg' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on it {{.*}}
	KEEPS void i_gr_ptrinc() { [](auto *p) { ++*p; }(this); } // W in gr_ptrinc k
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'i_gr_ptrinc' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator++', which it calls on it{{.*}}
	KEEPS void i_gr_nested() { [](auto &r) { [&] { ++r; }(); }(*this); } // W in gr_nested k
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'i_gr_nested' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator++', which it calls on it{{.*}}
	KEEPS void i_gr_named() { auto f = [](auto &r) { ++r; }; f(*this); } // W in gr_named k
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'i_gr_named' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator++', which it calls on it {{.*}}
	KEEPS void i_gr_run() { fg_RunG([&](auto _n) { ++*this; }); } // W in gr_run k
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'i_gr_run' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator++', which it calls on it he{{.*}}
	KEEPS void i_gr_runthis() { fg_RunG([&](auto _n) { f_D(); }); } // W in gr_runthis k
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'i_gr_runthis' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_D', which it calls on it here,{{.*}}
	KEEPS void i_gr_ret() { [](auto &r) -> int { return r; }(*this); } // W in gr_ret k
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'i_gr_ret' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on it {{.*}}
	KEEPS void i_gr_switch() { [](auto &r) { switch (r) { default: break; } }(*this); } // W in gr_switch k
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'i_gr_switch' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on {{.*}}
	KEEPS void i_gr_add() { [](auto &r) { return r + 1; }(*this); } // W in gr_add k
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'i_gr_add' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator int', which it calls on it {{.*}}
	KEEPS void i_gr_cast() { [](auto &r) { return (long)r; }(*this); } // W in gr_cast k
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'i_gr_cast' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'operator long', which it calls on i{{.*}}
};

struct CT; namespace std { template <typename T> struct tuple_size; template <unsigned long N, typename T> struct tuple_element; template <> struct tuple_size<CT> { static constexpr int value = 2; }; template <unsigned long N> struct tuple_element<N, CT> { using type = int; }; }
struct CT : CM { int m_n; template <unsigned long N> int get() &; KEEPS void i_bindget() { auto &[a, b] = *this; m_n = a; } }; // W in bindget k
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'i_bindget' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'get', which it calls on it here, is{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:102: warning: 'i_bindget' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'get', which it calls on it here, is{{.*}}
void o_bindget(KEEPS CT &_t) { auto &[a, b] = _t; } // W out bindget k
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_t' is declared to keep its entries where they are (DMibKeepsEntries), but 'get' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:42: warning: '_t' is declared to keep its entries where they are (DMibKeepsEntries), but 'get' isn't declared to keep entries (DMibAddsEntry, DMibGivesEn{{.*}}

struct CU : CM {
	void f_Und(); KEEPS DMibUnverified void f_Said() { f_Und(); } // C said, and not held to
	KEEPS void f_Held() { f_Und(); } // W the same, held to it
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'f_Held' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_Und', which it calls on it here, isn{{.*}}
	KEEPS void f_Calls() { f_Said(); } // C what is said is believed at a call
	DMibUnverified void f_NoWord() { f_Und(); } // C without a word it says nothing
	KEEPS void f_CallsNoWord() { f_NoWord(); } // W nor to a call
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'f_CallsNoWord' is declared DMibKeepsEntries, which its callers take to keep the entries of its object, but 'f_NoWord', which it calls on it{{.*}}
	KEEPS void f_Asserts() { __asm__("int $3"); } // C assembly that is given nothing
	KEEPS void f_Default(int _n = 0) { struct CIn { int m_x = 1; }; CIn In{}; (void)In; } // C nothing of its own
};
void u1(KEEPS CU &_u) { _u.f_Said(); } // C believed
void u2(KEEPS CU &_u) { _u.f_NoWord(); } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: '_u' is declared to keep its entries where they are (DMibKeepsEntries), but 'f_NoWord' isn't declared to keep entries (DMibAddsEntry, DMibGi{{.*}}
