// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A temporary, or a part of it held by value, that nothing extends ends with its full expression: a view of it that is returned,
// stored beyond the function or held by a local that can be read after that is reported (7.5.1, R37, R184). One that a variable
// extends ends with that variable.
#include "malterlib-actor-phase.h"
#include <initializer_list>
struct CD { int m_V = 0; int *m_pOut = nullptr; int m_a[4] = {}; CD(); CD(CD const &); ~CD(); DMibReturnsPart() int const *f_Part() const; int const *f_Other() const; CD f_Copy() const; };
struct CHolds { int const *m_p; };
struct CAgg { CD const &m_r; };
struct CKeeper { CKeeper(DMibKeepsArgument CD const &_D); ~CKeeper(); CD const *m_p; };
struct CSlice { char const *m_p; int m_n; };
struct CText { CText(); CText(CText const &); ~CText(); DMibReturnsPart() char const *f_GetStr() const; DMibReturnsPart() CSlice f_View() const; DMibReturnsPart() CText const &f_Self() const; char *m_pData; };
struct CIt { CD const *m_p; CD const &operator * () const; CIt &operator ++ (); bool operator != (CIt const &) const; };
struct CItems { CItems(); CItems(CItems const &); ~CItems(); DMibReturnsPart() CIt begin() const; DMibReturnsPart() CIt end() const; CD *m_pData; };
CD fg_MkD(); CText fg_MkStr(); CItems fg_MkVec();
int const *fg_PartOf(DMibReturnsPart() CD const &_d); int const *fg_PartOfDef(DMibReturnsPart() CD const &_d = CD()); int const &fg_RefOf(DMibReturnsPart() CD const &_d); CD const &fg_Same(DMibReturnsPart() CD const &_d);
CItems const &fg_SameVec(DMibReturnsPart() CItems const &_d);
int fg_Read(int const *); void fg_Log(char const *); void fg_Log(CSlice); void fg_Use(CD const &);
void fg_Keep(DMibKeepsArgument CD const &_D); bool fg_Bool();
inline int const *g_p; inline CD const *g_pD; inline int g_n; inline CHolds g_h; inline CD g_D; inline char const *g_pStr; inline CSlice g_View;
// Stored beyond the function
void a01() { g_p = fg_PartOf(fg_MkD()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a02() { g_p = &static_cast<CD const &>(CD()).m_V; } // W a part of it by value
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a03() { g_p = CD().m_a; } // W an array in it
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a04() { g_p = fg_MkD().f_Part(); } // W the object form
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a05() { g_pStr = fg_MkStr().f_GetStr(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a06() { g_View = fg_MkStr().f_View(); } // W held by an object
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a07() { g_h = CHolds{fg_PartOf(fg_MkD())}; } // W in a temporary object, copied
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a08() { g_p = fg_PartOfDef(); } // W a default argument's ends with the call's expression
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a09() { fg_Keep(fg_MkD()); } // W given to what keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a10() { g_p = fg_Bool() ? fg_PartOf(fg_MkD()) : &g_n; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void a11() { g_p = fg_MkD().m_pOut; } // C what it only points to
void a12() { g_p = fg_PartOf(g_D); } // C a global's
void a13() { g_n = *fg_PartOf(fg_MkD()); } // C a value read in time
void a14() { g_p = fg_MkD().f_Other(); } // C (limit) undeclared
void a15() { static CD const &r = fg_MkD(); g_p = fg_PartOf(r); } // C extended by what never ends
struct CObj { int const *m_p; CD m_D; void f_01() { m_p = fg_PartOf(fg_MkD()); } // W a member
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
	void f_02() { m_p = fg_PartOf(m_D); } // C
	void f_03() { m_D = fg_MkD(); } }; // C a copy
// Returned
int const *b01() { return fg_PartOf(fg_MkD()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
int const &b02() { return fg_RefOf(fg_MkD()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
CD const &b03() { return fg_Same(CD()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
char const *b04() { return fg_MkStr().f_GetStr(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
CSlice b05() { return fg_MkStr().f_View(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
CIt b06() { return fg_MkVec().begin(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
int const *b07() { CD const &r = fg_MkD(); return fg_PartOf(r); } // W extended: ends with r
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: the temporary 'r' is bound to ends with 'r', but a view of it is returned here; keep it only in what ends no later, or give what is kept a variable of{{.*}}
CD b08() { return fg_Same(fg_MkD()); } // C a copy
CD b09() { return fg_MkD().f_Copy(); } // C
int b10() { return *fg_PartOf(fg_MkD()); } // C
CText b11() { return fg_MkStr().f_Self(); } // C a copy
int const *b12(CD const *_p) { return fg_MkD().m_pOut; } // C
// Held by a local
void c01() { int const *p = fg_PartOf(fg_MkD()); g_n = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void c02() { int const &r = fg_RefOf(fg_MkD()); g_n = r; } // W a reference to what a call gives extends nothing
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'r', which can be read after that; keep it only in w{{.*}}
void c03() { CHolds h{fg_PartOf(fg_MkD())}; g_n = *h.m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'h', which can be read after that; keep it only in w{{.*}}
void c04() { int const *p = nullptr; p = &static_cast<CD const &>(CD()).m_V; g_n = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void c05() { CSlice v = fg_MkStr().f_View(); fg_Log(v); } // W a view of a temporary string
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'v', which can be read after that; keep it only in w{{.*}}
void c06() { char const *p = fg_MkStr().f_GetStr(); fg_Log(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void c07() { CIt i = fg_MkVec().begin(); g_pD = &*i; } // W an iterator into a temporary container
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'i', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'i' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:49: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void c08() { CKeeper K{fg_MkD()}; g_n = K.m_p->m_V; } // W kept by a local's constructor
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'K', which can be read after that; keep it only in w{{.*}}
void c09() { int const *p = nullptr; { CD const &r = fg_MkD(); p = fg_PartOf(r); } g_n = *p; } // W extended: ends with r
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: the temporary 'r' is bound to ends with 'r', but a view of it is kept here in 'p', which can be read after that; keep it only in what ends no later, o{{.*}}
void c10() { int const *p; for (int i = 0; i < 2; ++i) { if (i) g_n = *p; p = fg_PartOf(fg_MkD()); } } // W read on the next round
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void c11() { if (int const *p = fg_PartOf(fg_MkD()); p) g_n = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void c12() { int const *p; int n = (p = fg_PartOf(fg_MkD()), *p); g_n = n; } // C used within the expression
void c13() { int const *p; g_n = (p = fg_PartOf(fg_MkD()), *p); g_n = *p; } // W and after it
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void c14() { CD const &r = fg_MkD(); int const *p = fg_PartOf(r); g_n = *p; } // C extended
void c15() { int const &r = static_cast<CD &&>(CD()).m_V; g_n = r; } // C a cast of it extends it
void c16() { int const &r = CD().m_V; g_n = r; } // C a member bound to a reference extends the whole
void c17() { int const &r = CD().m_a[1]; g_n = r; } // C and an element
void c18() { CAgg a{fg_MkD()}; fg_Use(a.m_r); } // C an aggregate's reference member extends
void c19() { CAgg a(fg_MkD()); fg_Use(a.m_r); } // W in parentheses it doesn't
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'a', which can be read after that; keep it only in w{{.*}}
void c20() { CD const &r = fg_Bool() ? fg_MkD() : CD(); int const *p = fg_PartOf(r); g_n = *p; } // C
void c21() { fg_Log(fg_MkStr().f_GetStr()); g_n = fg_Read(fg_PartOf(fg_MkD())); fg_Use(fg_Same(CD())); } // C
void c22() { CText s = fg_MkStr().f_Self(); fg_Log(s.f_GetStr()); } // C a copy
void c23() { auto &&r = fg_MkVec(); for (auto const &D : r) fg_Use(D); } // C
void c24() { for (auto const &D : fg_MkVec()) fg_Use(D); } // C the range is bound to it
void c25() { fg_Read(CHolds{fg_PartOf(fg_MkD())}.m_p); } // C held by a temporary of the same expression
void c26() { int const *p = fg_PartOf(fg_MkD()); p = &g_n; g_n = *p; } // W (limit) another value before it is read
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void c27() { auto [a, b] = CSlice(fg_MkStr().f_View()); fg_Log(a); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in '[a, b]', which can be read after that; keep it only{{.*}}
void c28() { CD const &a = fg_MkD(), &b = fg_Same(a); fg_Use(b); } // C
// In a closure
void d01() { auto l = [&] { g_p = fg_PartOf(fg_MkD()); }; l(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void d02() { auto l = [&](CD const &_d) { int const *p = fg_PartOf(_d); g_n = *p; }; l(fg_MkD()); } // C ends after the call
void d03() { auto l = [r = fg_MkD()] { int const *p = fg_PartOf(r); g_n = *p; }; l(); } // C
// With a parameter that is declared to be kept beside it
void e01(DMibKeepsArgument CD const &_D) { int const *p = fg_PartOf(fg_MkD()); g_n = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
void e02(DMibKeepsArgument CD const &_D) { int const *p = nullptr; { CD D; p = fg_PartOf(D); } g_n = *p; } // W a local's
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'D' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'D''s and can be read after 'D' ends; keep {{.*}}
// The array behind a list
struct CLists { std::initializer_list<int> m_l; };
void f01() { std::initializer_list<int> l = {1, 2}; for (int i : l) g_n = i; } // C lives with l
inline CLists g_l; inline std::initializer_list<int> g_List; void fg_List(std::initializer_list<int> _l);
void f02() { g_List = {1, 2}; } // C (limit) the array behind a list isn't followed
void f03() { fg_List({1, 2}); } // C
void f04() { std::initializer_list<int> l = {1, 2}; g_List = l; } // C (limit)
// Kept by an object
struct CReg { void f_Add(DMibKeepsArgument CD const &_D); void f_AddP(DMibKeepsArgument CD const *_p); void f_Move(DMibKeepsArgument CD &&_D); void f_Value(DMibKeepsArgument CD _D); void f_Look(CD const &_D); };
struct CTextView { CTextView(DMibKeepsArgument CText const &_s); CTextView(CTextView const &) = default; int f_Len() const; char const *m_p; };
void fg_Len(CTextView); inline CReg g_Reg; inline CTextView g_TextView{CText()}; // W in the initializer of a variable
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void h01() { g_Reg.f_Add(fg_MkD()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void h02() { g_Reg.f_Look(fg_MkD()); } // C
void h03() { g_Reg.f_Move(fg_MkD()); g_Reg.f_Value(fg_MkD()); } // C its value is kept
void h04() { CReg R; R.f_Add(fg_MkD()); } // W R can read it after
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'R', which can be read after that; keep it only in w{{.*}}
void h05() { CReg().f_Add(fg_MkD()); } // C kept by a temporary of the same expression
void h06() { CTextView v = fg_MkStr(); fg_Len(v); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'v', which can be read after that; keep it only in w{{.*}}
void h07() { fg_Len(fg_MkStr()); fg_Len(CTextView(fg_MkStr())); g_n = CTextView(fg_MkStr()).f_Len(); } // C
void h08() { g_TextView = CTextView(fg_MkStr()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
CTextView h09() { return fg_MkStr(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
void h10() { auto *p = new CKeeper(fg_MkD()); g_pD = p->m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:54: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void h11() { auto *p = new CHolds{fg_PartOf(fg_MkD())}; g_n = *p->m_p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void h12() { throw CHolds{fg_PartOf(fg_MkD())}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:27: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
// Owners and callables
template <typename t_C> struct TCOwn { TCOwn(t_C *); TCOwn(TCOwn &&); ~TCOwn(); DMibReturnsPart() t_C *f_Get() const; t_C *m_p; };
void i01() { NMib::NStorage::TCSharedPointer<CD> p; g_pD = NMib::NStorage::TCSharedPointer<CD>(p).f_Get(); } // C another owner keeps it
struct CCall { int m_V; void operator () () const; }; void fg_KeepCall(DMibKeepsArgument CCall const &_f); CCall fg_MkCall();
void i02() { fg_KeepCall(fg_MkCall()); } // C what keeps a callable copies it
void i03() { g_p = &static_cast<CCall const &>(fg_MkCall()).m_V; } // W its own member
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
int const *i04(bool _b) { int const *p = nullptr; if (_b) p = fg_PartOf(fg_MkD()); return p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:91: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
void i05() { CD const *p = &fg_Same(CD()); { int const *q = &p->m_V; g_n = *q; } } // W
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'q', which can be read after that; keep it only in w{{.*}}
int fg_Two(int const *, int const *); void i06() { g_n = fg_Two(fg_PartOf(fg_MkD()), fg_PartOf(CD())); } // C
void i07() { int n = fg_PartOf(fg_MkD())[1]; CD D = fg_Same(CD()); D = fg_Same(CD()); g_D = fg_Same(CD()); g_n = n; } // C copies
void i08() { int const *p; while ((p = fg_PartOf(fg_MkD())) && *p) { } } // C used within the condition
void i09() { int const *p; while ((p = fg_PartOf(fg_MkD()))) g_n = *p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: a temporary made in this function ends with its full expression, but a view of it is kept here in 'p', which can be read after that; keep it only in w{{.*}}
// The kinds of temporary, one of each: extended and stored directly, and not extended
struct CConv { CConv(int); int m_V; }; struct CLit { int m_V; constexpr CLit(int _v) : m_V(_v) {} }; struct CPart { CD m_D; }; CPart fg_MkPart(); void fg_KeepN(DMibKeepsArgument int const &_n); void fg_KeepDef(DMibKeepsArgument CD const &_d = CD());
void j01() { CD const &d = fg_MkD(); g_p = &d.m_V; } // W a call's result by value
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: the temporary 'd' is bound to ends with 'd', but a view of it is kept here (stored where it can be read after that); keep it only in what ends no late{{.*}}
int const *j02() { CD const &d = fg_MkD(); return &d.m_V; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: the temporary 'd' is bound to ends with 'd', but a view of it is returned here; keep it only in what ends no later, or give what is kept a variable of{{.*}}
void j03() { CConv const &d = 5; g_p = &d.m_V; } // W a conversion
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: the temporary 'd' is bound to ends with 'd', but a view of it is kept here (stored where it can be read after that); keep it only in what ends no late{{.*}}
void j04() { using A = int[2]; auto const &a = A{1, 2}; g_p = &a[1]; } // W braces
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: the temporary 'a' is bound to ends with 'a', but a view of it is kept here (stored where it can be read after that); keep it only in what ends no late{{.*}}
void j05() { CD const &d = fg_Bool() ? fg_MkD() : CD(); g_p = &d.m_V; } // W a conditional's arm
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: the temporary 'd' is bound to ends with 'd', but a view of it is kept here (stored where it can be read after that); keep it only in what ends no late{{.*}}
void j06() { fg_KeepDef(); } // W a default argument
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void j07() { CD const &d = fg_MkPart().m_D; g_p = &d.m_V; } // W a member of a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: the temporary 'd' is bound to ends with 'd', but a view of it is kept here (stored where it can be read after that); keep it only in what ends no late{{.*}}
void j08() { for (auto const &D : fg_MkVec()) g_pD = &D; } // W an element of it
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '__begin1' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:54: warning: the temporary that a loop goes over ends with the loop, but a view of it is kept here (stored where it can be read after that); keep it only in what e{{.*}}
void j09() { for (int const &n : CD().m_a) g_p = &n; } // W the range
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: the temporary that a loop goes over ends with the loop, but a view of it is kept here (stored where it can be read after that); keep it only in what e{{.*}}
void j10() { CLit const &d = CLit{1}; g_p = &d.m_V; } // W a literal class
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: the temporary 'd' is bound to ends with 'd', but a view of it is kept here (stored where it can be read after that); keep it only in what ends no late{{.*}}
void j11() { int const &n = 5; g_p = &n; fg_KeepN(5); } // W a number
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: the temporary 'n' is bound to ends with 'n', but a view of it is kept here (stored where it can be read after that); keep it only in what ends no late{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:51: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void j12() { CD const &d = fg_MkD(); int const *p = &d.m_V; g_n = *p; } // C within its scope
void j13() { CD const &d = fg_MkD(); auto l = [&] { g_p = &d.m_V; }; l(); } // W in a named closure
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: the temporary 'd' is bound to ends with 'd', but a view of it is kept here (stored where it can be read after {{.*}}
void j14() { CD const &d = fg_MkD(); auto l = [&] { return d.m_V; }; g_n = l(); } // C a value
void j15() { CPart const &d = fg_MkPart(); g_D = d.m_D; g_p = d.m_D.m_pOut; } // C a copy, and what it points to
