// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs --embed-dir=%S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs --embed-dir=%S/Inputs

// The option KeptConstParameters and what a function returns of a parameter by reference or pointer to const.
// (a) In the callee: a parameter returned (a reference or pointer to it or to a part of it) is given back as declared
// when it is declared DMibReturnsPart(), or the function is a move or forward (MoveFunctions, ForwardFunctions);
// without the declaration it is reported as returned. Stored (a member, a global, a closure that leaves) it still
// needs DMibKeepsArgument. A copy returned by value returns nothing of it.
// (b) At the caller: the result of a call whose parameter is declared DMibReturnsPart() (or a forward) designates the
// argument, by the callee's declaration alone. Read through: free. Kept: the argument is kept: of the caller's own
// parameter its own (a); of a local that ends with its scope, reported at the caller. Of any other parameter by
// reference or pointer to const (declared DMibKeepsArgument: kept, not given back; not declared: the axiom) the result
// is not the argument, whatever its type can refer to (b').
// (d) A root with nothing the rule judges (no parameter by reference or pointer to const, no call that gives back what
// it is given) is neither taken for the rule nor refused for it.
// W: reported with the option; C: clean. With the option off (OFF) only DMibReturnsPart's own rule reports (fBranch, fNext).
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
struct CD { int m_V = 0; CD const *m_pNext = nullptr; };
inline CD const *g_p = nullptr;
inline int const *g_pInt = nullptr;
inline CD g_D;

// (a) the callee
CD const &fPlain(CD const &_r) { return _r; } // W returned, not declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:41: warning: '_r' is given by reference to const, which callers trust not{{.*}}is returned here; declare it DMibReturnsPart() if the result is meant to refer to the argument [malterlib-actor-phase]
CD const &fPart(DMibReturnsPart() CD const &_r) { return _r; } // C given back as declared
CD const &fKeeps(DMibKeepsArgument CD const &_r) { return _r; } // C declared to keep it
int const &fMember(DMibReturnsPart() CD const &_r) { return _r.m_V; } // C a part of it, declared
int const &fMemberPlain(CD const &_r) { return _r.m_V; } // W a part of it returned, not declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:48: warning: '_r' is given by reference to const{{.*}}is returned here{{.*}}
CD const *fPointer(DMibReturnsPart() CD const *_p) { return _p; } // C a pointer given back as declared
CD const *fPointerPlain(CD const *_p) { return _p; } // W a pointer returned, not declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:48: warning: '_p' is given by pointer to const{{.*}}is returned here{{.*}}
CD const *fAddress(DMibReturnsPart() CD const &_r) { return &_r; } // C its address, declared
CD fCopy(CD const &_r) { return _r; } // C a copy returned by value
int fValue(CD const &_r) { return _r.m_V; } // C a value
CD const &fStored(DMibReturnsPart() CD const &_r) { g_p = &_r; return _r; } // W stored: still needs DMibKeepsArgument
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:59: warning: '_r' is given by reference to const{{.*}}is kept here (stored where{{.*}}
CD const &fBranch(DMibReturnsPart() CD const &_r, CD const &_s, bool _b) { return _b ? _r : _s; } // W _s returned; W, also with the option off, by DMibReturnsPart's own rule
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:83: warning: '_s' is given by reference to const{{.*}}is returned here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:83: warning: 'fBranch' is declared to return a part of what it is given (D{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-3]]:83: warning: 'fBranch' is declared to return a part of what it is given (D{{.*}}
CD const *fNext(DMibReturnsPart() CD const &_r) { return _r.m_pNext; } // what it points to isn't a part of it: W, also with the option off, by DMibReturnsPart's own rule; C for this one
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:58: warning: 'fNext' is declared to return a part of what it is given (DM{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:58: warning: 'fNext' is declared to return a part of what it is given (DM{{.*}}
template <typename tf_CType> tf_CType &&fg_Forward(tf_CType &_Value) { return static_cast<tf_CType &&>(_Value); }
CD const &fForwarded(CD const &_r) { return fg_Forward<CD const &>(_r); } // W the forward needs no declaration; its caller does
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:45: warning: '_r' is given by reference to const{{.*}}is returned here{{.*}}

// A bodiless declared callee: its declaration alone.
CD const &fPartDeclared(DMibReturnsPart() CD const &_r);
CD const &fKeepsDeclared(DMibKeepsArgument CD const &_r);

// (b) the caller: what is given back designates the argument
int g1() { CD Local; return fPart(Local).m_V; } // C read through the result
int g2() { CD Local; return fKeeps(Local).m_V; } // W the call keeps the local (given by reference to a keeping parameter of a free function, as its address is: k7), read or not
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:36: warning: 'Local' ends with its scope{{.*}}
int g3(CD const &_x) { return fPart(_x).m_V; } // C read through the result
int g4(CD const &_x) { return fKeeps(_x).m_V; } // W given to a parameter that keeps
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:38: warning: '_x' is given by reference to const{{.*}}is kept here{{.*}}
CD const &g5(CD const &_x) { return fPart(_x); } // W returns a part of _x, not declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: '_x' is given by reference to const{{.*}}is returned here{{.*}}
CD const &g6(CD const &_x) { return fKeeps(_x); } // W given to one that keeps (the result isn't _x: b')
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:44: warning: '_x' is given by reference to const{{.*}}is kept here{{.*}}
void g7() { CD Local; g_p = &fKeeps(Local); } // W a keeping parameter keeps (g2), it gives nothing back (b')
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: 'Local' ends with its scope{{.*}}
void g7b() { static CD s_D; g_p = &fKeeps(s_D); } // C a keeping parameter gives nothing back (b'), of static data
void g8() { CD Local; g_p = &fPart(Local); } // W the local kept through what is given back
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:29: warning: 'Local' ends with its scope{{.*}}is kept here (stored where{{.*}}
CD const &g9(DMibReturnsPart() CD const &_x) { return fPart(_x); } // C returned as declared, through a declared callee
int g10(CD const &_x) { CD const &r = fPart(_x); return r.m_V; } // C a local view read
void g11() { CD Local; CD const &r = fPart(Local); g_p = &r; } // W through a local reference
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:58: warning: 'Local' ends with its scope{{.*}}is kept here (stored where{{.*}}
void g12() { static CD s_D; g_p = &fPart(s_D); } // C a static argument outlives the result
void g13() { g_p = &fPart(g_D); } // C a global argument
void g14() { CD Local; g_pInt = &fMember(Local); } // W a part of the local
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:33: warning: 'Local' ends with its scope{{.*}}is kept here (stored where{{.*}}
CD const &g15() { CD Local; return fPart(Local); } // W the local returned through what is given back
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:36: warning: 'Local' ends with its scope{{.*}}is returned here{{.*}}
void g16() { CD Local; g_p = &fPart(fPart(Local)); } // W passed on through two declared callees
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:30: warning: 'Local' ends with its scope{{.*}}is kept here (stored where{{.*}}
CD const &g17(DMibReturnsPart() CD const &_x) { return fPart(fPart(_x)); } // C passed on, declared
CD const &g18(CD const &_x) { return fPartDeclared(_x); } // W a bodiless declared callee, not declared here
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:38: warning: '_x' is given by reference to const{{.*}}is returned here{{.*}}
void g19() { CD Local; g_p = &fPartDeclared(Local); } // W a bodiless declared callee
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:30: warning: 'Local' ends with its scope{{.*}}is kept here (stored where{{.*}}
void g20() { CD Local; g_p = &fKeepsDeclared(Local); } // W a bodiless keeping callee keeps it too (g2)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:46: warning: 'Local' ends with its scope{{.*}}
void g20b() { static CD s_D; g_p = &fKeepsDeclared(s_D); } // C a bodiless keeping callee gives nothing back (b')
void g21() { CD Local; g_p = &fPlain(Local); } // C by fPlain's declaration it gives nothing back (fPlain is reported)
void g22() { CD Local; g_p = fPointer(&Local); } // W a pointer to the local, given back
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:30: warning: 'Local' ends with its scope{{.*}}is kept here (stored where{{.*}}
void g23() { CD Local; g_p = &fg_Forward<CD const &>(Local); } // W a forward gives back its argument
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:30: warning: 'Local' ends with its scope{{.*}}is kept here (stored where{{.*}}
void g24(CD _Value) { g_p = &fPart(_Value); } // W a parameter by value ends with the call
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:29: warning: '_Value' ends with its scope{{.*}}is kept here (stored where{{.*}}
void g25() { CD Local; CD const *p = &fPart(Local); (void)p->m_V; } // C kept in a local only
void g27() { CD Local; CD const *p = &Local; g_p = fPointer(p); } // W through a local pointer
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:52: warning: 'Local' ends with its scope{{.*}}is kept here (stored where{{.*}}

// A member function returning a part of its object isn't this rule's subject: `this` is no parameter. A caller keeping
// what it gives of a local object is (local lifetime): a result that doesn't declare where it comes from designates
// its object.
struct CHolder { CD m_D; CD const &f_Get() const { return m_D; } };
void g26() { CHolder Local; g_p = &Local.f_Get(); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:35: warning: 'Local' ends with its scope, but a view of it{{.*}}

// (b') what a call gives is the argument only as declared: a pointer result of a callee given the parameter
struct CR { int m_V = 0; };
CR *fNew(CD const &_r);
DMibReturnsNew CR *fDeclaredNew(CD const &_r);
CR *fMade(CD const &_r) { return new CR{_r.m_V}; }
void *fUntyped(CD const &_r);
int fNumber(CD const &_r);
CR *h1(CD const &_x) { return fNew(_x); } // C bodiless
CR *h2(CD const &_x) { return fDeclaredNew(_x); } // C declared DMibReturnsNew
CR *h3(CD const &_x) { return fMade(_x); } // C a body returning what it makes
void *h4(CD const &_x) { return fUntyped(_x); } // C void *
int h5(CD const &_x) { return fNumber(_x); } // C a value
void h6() { CD Local; g_p = reinterpret_cast<CD const *>(fUntyped(Local)); } // C a local given to it

// (d) #embed refuses its root: only one the rule judges is refused for it
static constexpr char const gc_Script[] = {
#embed <ClangTidyOptions.yaml> limit(4)
, '\0' }; // C a variable's initializer
int fEmbed() { static constexpr char const c_Script[] = {
#embed <ClangTidyOptions.yaml> limit(4)
, '\0' }; return c_Script[0]; } // C no parameter, no call giving back
int fEmbedParameter(CD const &_x) { static constexpr char const c_Script[] = { // W refused: it has a parameter the rule judges
#embed <ClangTidyOptions.yaml> limit(4)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:1: warning: 'fEmbedParameter' is not analysed by the malterlib checks because it uses #embed; nothing in it is verified or credited (DMibKeepsArgument) [malterlib-actor-phase]
, '\0' }; return c_Script[0] + _x.m_V; }

// (e) at the caller a parameter declared DMibKeepsArgument whose type names a template parameter keeps only what a
// copy of its value can refer to, by the instantiated type (a pointer, a reference, a view, a class holding one): a
// plain value is copied, nothing kept; one written without a template parameter keeps the object itself, as declared.
// (f) a local's address (or the caller's own parameter's referent) carried by what is kept: reported at the caller.
template <typename tf_CType> struct TCKeeper { tf_CType m_Value; void f_Insert(DMibKeepsArgument tf_CType const &_Value) { m_Value = _Value; } };
template <typename tf_CType> struct TCSetter { tf_CType m_Value; void f_Set(tf_CType const &_Other) { m_Value = _Other; } }; // W only of TCSetter<CD const *> (s2)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:113: warning: '_Other' is given by reference to const{{.*}}is kept here (stored where{{.*}}
struct CPlainValue { int m_V = 0; };
void k1(TCKeeper<CPlainValue> &_Keeper, CPlainValue const &_x) { _Keeper.f_Insert(_x); } // C a plain value copied
void k1b(TCKeeper<CD> &_Keeper, CD const &_x) { _Keeper.f_Insert(_x); } // C CD holds a raw pointer (m_pNext): what it points to isn't a part of _x (j)
void k2(TCKeeper<CD const *> &_Keeper, CD const &_x) { _Keeper.f_Insert(&_x); } // W the caller's own parameter's address kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:73: warning: '_x' is given by reference to const{{.*}}is kept here (stored where{{.*}}
void k3(TCKeeper<CD const *> &_Keeper) { CD Local; _Keeper.f_Insert(&Local); } // W a local's address kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:69: warning: 'Local' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there only what outlives what keeps it [malterlib-actor-phase]
void k4(TCKeeper<CD const *> &_Keeper) { static CD s_D; _Keeper.f_Insert(&s_D); } // C a static's address
void k5(TCKeeper<int> &_Keeper) { int Local = 1; _Keeper.f_Insert(Local); } // C a number copied
void k6(TCKeeper<CD const *> &_Keeper, CD const *_p) { _Keeper.f_Insert(_p); } // W the caller's own pointer parameter kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:73: warning: '_p' is given by pointer to const{{.*}}is kept here (stored where{{.*}}
void s1(TCSetter<CPlainValue> &_Setter, CPlainValue const &_x) { _Setter.f_Set(_x); } // C the callee copies a plain value
void s2(TCSetter<CD const *> &_Setter, CD const &_x) { _Setter.f_Set(&_x); } // C here: the callee's keeping is reported in the callee
void fKeepsPointer(DMibKeepsArgument CD const *_p);
void k7() { CD Local; fKeepsPointer(&Local); } // W a local's address given to a keeping pointer parameter
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: 'Local' ends with its scope{{.*}}
void k8() { CD Local; fKeepsDeclared(Local); } // W a local given by reference to a keeping parameter of a free function written without a template parameter, as its address is (k7)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:38: warning: 'Local' ends with its scope{{.*}}
void fKeepsBody(DMibKeepsArgument CD const &_r) { (void)_r; }
void k8b() { CD Local; fKeepsBody(Local); } // W with a body too
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:35: warning: 'Local' ends with its scope{{.*}}
template <typename tf_CType> void fKeepsTemplate(DMibKeepsArgument tf_CType const &_r);
void k8c() { CD Local; fKeepsTemplate(Local); } // C a parameter written with a template parameter keeps what a copy of the value refers to
void k9(CD const &_x) { fKeepsDeclared(_x); } // W the caller's own parameter, kept itself as declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:40: warning: '_x' is given by reference to const{{.*}}is kept here{{.*}}
void k10() { CD Local; CD const *p = &Local; fKeepsPointer(p); } // W through a local pointer
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:60: warning: 'Local' ends with its scope{{.*}}
void k11(CD const *_p) { CD const *p = _p; g_p = &fPart(*p); } // W what the caller's own pointer parameter points to, through a local pointer
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:50: warning: '_p' is given by pointer to const{{.*}}is kept here{{.*}}
void k12() { static CD s_D; CD const *p = &s_D; g_p = &fPart(*p); } // C what a local pointer points to isn't the local

// (h) a closure that captures the parameter keeps it only when it leaves: called only in place (calledOnlyInPlace:
// called where written, kept in a local and only called there, given to a parameter declared
// DMibRunsGivenFunctionInPlace) or run when the scope ends (a scope exit) it doesn't. References and pointers alike.
struct CS { char const *m_p = nullptr; };
template <typename tf_FFunction> void fg_KeepFunction(tf_FFunction &&_fFunction) { static tf_FFunction s_fFunction = static_cast<tf_FFunction &&>(_fFunction); (void)s_fFunction; }
template <typename tf_FFunction> void fg_RunHere(DMibRunsGivenFunctionInPlace tf_FFunction &&_fFunction) { _fFunction(); }
int c1(CS const &_p) { auto fGet = [&]() -> int { return _p.m_p ? 1 : 0; }; return fGet(); } // C kept in a local and only called
int c2(char const *_p) { auto fGet = [&]() -> int { return _p ? 1 : 0; }; return fGet(); } // C the same of a pointer
int c3(CS const &_p) { auto const &r = _p; auto fGet = [&r]() -> int { return r.m_p ? 1 : 0; }; return fGet(); } // C through a local reference
int c4(CS const &_p) { return [&]() -> int { return _p.m_p ? 1 : 0; }(); } // C called where written
void c5(CS const &_p) { fg_KeepFunction([&] { (void)_p.m_p; }); } // W given to a function not declared to run it in place
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:42: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
void c6(char const *_p) { fg_KeepFunction([&] { (void)_p; }); } // W the same of a pointer (its slot captured by reference)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:44: warning: '_p' is given by pointer to const{{.*}}is kept here{{.*}}
void c7(CS const &_p) { fg_RunHere([&] { (void)_p.m_p; }); } // C given to a parameter declared DMibRunsGivenFunctionInPlace
int c8(CS const &_p) { auto Guard = g_OnScopeExit / [&] { (void)_p.m_p; }; return 0; } // C a scope exit runs it before the function returns
int c9(CS const &_p) { auto fGet = [&]() -> int { return _p.m_p ? 1 : 0; }; fg_KeepFunction(fGet); return fGet(); } // W kept in a local, called and passed on
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
auto c10(CS const &_p) { return [&]() -> int { return _p.m_p ? 1 : 0; }; } // W returned
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:34: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
// In place is transitive: a local closure is in place when every name of it is called (or captured) in the body or
// in the body of a closure that is itself in place; a cycle is in place when the whole cycle is. A deducing-this
// lambda is in place like any other, its explicit object parameter a name of it. A coroutine lambda never is.
int c12(CS const &_p) { auto fLeft = [&](int _i) -> int { return _p.m_p ? _i : 0; }; auto fOuter = [&]() -> int { return fLeft(1) + fLeft(2); }; return fLeft(3) + fOuter(); } // C called from a closure that is only called
int c13(CS const &_p) { auto fA = [&]() -> int { return _p.m_p ? 1 : 0; }; auto fB = [&]() -> int { return fA(); }; auto fC = [&]() -> int { return fB(); }; return fC(); } // C a chain
void c14(CS const &_p) { auto fA = [&]() -> int { return _p.m_p ? 1 : 0; }; auto fB = [&]() -> int { return fA(); }; fg_KeepFunction(fB); } // W the closure calling it leaves; W the local fA it captures
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:88: warning: 'fA' ends with its scope, but a view of it{{.*}}
int c15(CS const &_p) { auto fA = [&]() -> int { return _p.m_p ? 1 : 0; }; auto fB = [fA]() -> int { return fA(); }; return fB(); } // C copied into a closure that is only called
int c16(CS const &_p) { auto fA = [&]() -> int { return _p.m_p ? 1 : 0; }; auto fB = [fC = fA]() -> int { return fC(); }; return fB(); } // W an init capture is a new variable, not followed
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:36: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
int c17(CS const &_p) { auto fA = [&]() -> int { return _p.m_p ? 1 : 0; }; auto fB = [&](auto _x) -> int { return fA() + _x; }; return fB(1); } // C called from a generic closure's specialization
int c18(CS const &_p) { auto fRec = [&](this auto &&_fSelf, CS const *_pC, int _n) -> int { auto fGet = [&]() -> int { return _pC->m_p ? 1 : 0; }; return _n ? _fSelf(_pC, _n - 1) : fGet(); }; return fRec(&_p, 3); } // C deducing this, held in a local and only called
void c19(CS const &_p) { auto fRec = [&](this auto &&_fSelf, int _n) -> int { if (_n) fg_KeepFunction(_fSelf); return _p.m_p ? 1 : 0; }; fRec(3); } // W it gives itself away
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:39: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
int c20(CS const &_p) { return [&](this auto &&_fSelf, int _n) -> int { return _n ? _fSelf(_n - 1) : (_p.m_p ? 1 : 0); }(3); } // C deducing this, called where written
int c21(CS const &_p) { NMib::NFunction::TCFunction<int (int)> fRec = [&](int _n) -> int { return _n ? fRec(_n - 1) : (_p.m_p ? 1 : 0); }; return fRec(3); } // C a cycle through a local TCFunction
void c22(CS const &_p) { NMib::NFunction::TCFunction<int (int)> fRec = [&](int _n) -> int { fg_KeepFunction(fRec); return _p.m_p ? 1 : 0; }; fRec(3); } // W it gives itself away; W the local fRec it captures
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:73: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:73: warning: 'fRec' ends with its scope, but a view of it{{.*}}
int c22a(CS const &_p) { auto fRec = [&](this auto &&_fSelf, int _n) -> int { return _p.m_p ? _n : 0; }; return fRec.operator ()(3); } // C deducing this, called by naming its call operator
int c22b(CS const &_p) { auto fRec = [&](this auto &&_fSelf, int _n) -> int { return _n ? _fSelf.operator ()(_n - 1) : (_p.m_p ? 1 : 0); }; return fRec(3); } // C the same through its explicit object
int c22c(CS const &_p) { NMib::NFunction::TCFunction<int (int)> fRec; auto fFind = [&](int _n) -> int { return _n ? fRec(_n - 1) : (_p.m_p ? 1 : 0); }; fRec = fFind; return fFind(3); } // C a cycle through a local TCFunction assigned the closure's local
int c22d(CS const &_p) { NMib::NFunction::TCFunction<int (int)> fRec; fRec = [&](int _n) -> int { return _n ? fRec(_n - 1) : (_p.m_p ? 1 : 0); }; return fRec(3); } // C a local TCFunction assigned the closure
struct CFunctionHolder { NMib::NFunction::TCFunction<int (int)> m_fFunction; };
void c22e(CS const &_p, CFunctionHolder &o_Holder) { NMib::NFunction::TCFunction<int (int)> fRec; auto fFind = [&](int _n) -> int { return _p.m_p ? _n : 0; }; fRec = fFind; o_Holder.m_fFunction = fRec; } // W the local it is assigned to is stored
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:113: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
NMib::NFunction::TCFunction<int (int)> c22f(CS const &_p) { NMib::NFunction::TCFunction<int (int)> fRec; return fRec = [&](int _n) -> int { return _p.m_p ? _n : 0; }; } // W the assignment's result is returned
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:121: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
template <typename tf_CType> int c23(CS const &_p, tf_CType _n) { auto fA = [&]() -> int { return _p.m_p ? 1 : 0; }; auto fB = [&]() -> int { return fA() + _n; }; return fB(); } // C in an instantiation
int c23i(CS const &_p) { return c23(_p, 1); }
NMib::NConcurrency::TCFuture<int> c24(CS const &_p) { auto fDo = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }; auto fOuter = [&]() { (void)fDo(); }; fOuter(); co_return 0; } // W a coroutine lambda isn't in place
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:67: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}

// (i) what is stored keeps the parameter only when it can carry a view of it (the destination's type: a pointer, a
// reference, a view, a class holding one); a number, a bool or an enumeration read out of or computed from it is a
// copy; an address made an integer by a cast written there stays kept.
enum class EKind { First, Second };
struct CData { unsigned long long m_Number = 0; bool m_bFlag = false; EKind m_Kind = EKind::First; int m_Field = 0; unsigned long long f_ToInt(unsigned long long _Default) const; bool const &f_Boolean() const; };
int const &fg_Field(DMibReturnsPart() CData const &_Data);
unsigned long long fg_Number(CData const &_Data);
struct CStats { unsigned long long m_Number = 0; bool m_bFlag = false; EKind m_Kind = EKind::First; int const *m_pField = nullptr; unsigned long m_Address = 0; };
struct CRange { unsigned long m_iStart; unsigned long m_nLength; };
inline CStats g_Stats;
void v1(CData const &_Data) { g_Stats.m_Number = _Data.f_ToInt(0); } // C a 64-bit number by value
void v2(CData const &_Data) { g_Stats.m_bFlag = _Data.f_Boolean(); } // C a bool read through a reference
void v3(CData const &_Data) { g_Stats.m_Kind = _Data.m_Kind; } // C an enumeration
void v4(CData const &_Data) { g_Stats.m_Number = fg_Number(_Data) + 1; } // C computed
void v5(CData const &_Data, bool &o_bFlag) { o_bFlag = _Data.m_bFlag; } // C through an out parameter
CRange v6(CData const &_Data) { return CRange{_Data.m_Number, _Data.m_Number + 1}; } // C a value made of numbers
void v7(CData const &_Data) { g_Stats.m_pField = &_Data.m_Field; } // W an address of a part
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:50: warning: '_Data' is given by reference to const{{.*}}is kept here{{.*}}
void v8(CData const &_Data) { g_Stats.m_pField = &fg_Field(_Data); } // W through a declared accessor
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:50: warning: '_Data' is given by reference to const{{.*}}is kept here{{.*}}
void v9(CData const &_Data) { g_Stats.m_Address = reinterpret_cast<unsigned long>(&_Data); } // W an address made an integer
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: '_Data' is given by reference to const{{.*}}is kept here{{.*}}

// (j) a part of the parameter: itself, its subobjects held by value, and what an owner member of it owns; not what a
// raw pointer or reference member of it points to (its own lifetime): a copy of such a pointer keeps nothing of it.
struct COperation { char const *m_pNewName = nullptr; NMib::NStorage::TCSharedPointer<CD> m_pShared; };
struct CColumn { char const *m_pName = nullptr; CD const *m_pD = nullptr; };
inline CColumn g_Column;
void j1(COperation const &_Operation) { g_Column.m_pName = _Operation.m_pNewName; } // C a raw pointer member's pointee
void j2(COperation const &_Operation) { g_Column.m_pD = _Operation.m_pShared.f_Get(); } // W what an owner member owns, without the ownership
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:57: warning: '_Operation' is given by reference to const{{.*}}is kept here{{.*}}
void j3(CD const &_x) { g_p = _x.m_pNext; } // C a raw pointer member's pointee
// The same of a container's elements: a pointer element is a part of the container, what it points to isn't.
inline char const *g_pElement = nullptr;
inline char const *const *g_ppElement = nullptr;
void j4(NMib::NContainer::TCVector<char const *> const &_Ptrs) { for (auto p : _Ptrs) g_pElement = p; } // C
void j5(NMib::NContainer::TCVector<char const *> const &_Ptrs) { for (auto const &p : _Ptrs) g_pElement = p; } // C
void j6(NMib::NContainer::TCVector<char const *> const &_Ptrs) { for (auto const &p : _Ptrs) g_ppElement = &p; } // W the element itself
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:108: warning: '_Ptrs' is given by reference to const{{.*}}is kept here{{.*}}
// A coroutine closure kept in a local whose every call is awaited there doesn't leave (l); stored, it does (a3).
NMib::NConcurrency::TCFuture<int> c11(CS const &_p) { auto fGet = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }; co_return co_await fGet(); } // C

// (g) DMibKeepsArgument on a parameter of a constructor or a non-static member function: the object keeps the
// argument as long as it lives. The object in the function's own storage (a local, a temporary) keeps nothing beyond
// it: what is done with it is done with the argument (stored: kept; returned: a returned part; given on: by the
// receiving declaration); the function's result object: returned; anywhere else: kept there. A copy the compiler makes
// copies what the object designates.
struct CIt { int const *m_p = nullptr; CIt() = default; CIt(DMibKeepsArgument CIt const &_Other) : m_p(_Other.m_p) {} int f_Get() const { return *m_p; } };
struct CView { int const &m_r; CView(DMibKeepsArgument int const &_r) : m_r(_r) {} };
inline CIt g_It;
void fg_KeepView(DMibKeepsArgument CView _View);
int w1(CIt const &_It) { CIt Local(_It); return Local.f_Get(); } // C a local view, only read
int w2(int const &_x) { CView View(_x); return View.m_r; } // C
void w3(CIt const &_It) { g_It.m_p = CIt(_It).m_p; } // W what designates the argument kept in a global
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:38: warning: '_It' is given by reference to const{{.*}}is kept here{{.*}}
CIt w4(CIt const &_It) { return CIt(_It); } // W returned: a returned part
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: '_It' is given by reference to const{{.*}}is returned here{{.*}}
CIt w4b(DMibReturnsPart() CIt const &_It) { return CIt(_It); } // C returned as declared
void w5(int const &_x) { CView View(_x); fg_KeepView(View); } // W a local view given to a keeping parameter
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:54: warning: '_x' is given by reference to const{{.*}}is kept here{{.*}}
int const *w6(int const &_x) { CView View(_x); return &View.m_r; } // W what the local view refers to, returned
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:55: warning: '_x' is given by reference to const{{.*}}is returned here{{.*}}
struct CItHolder { CIt m_It; void f_Set(CIt const &_It) { m_It = CIt(_It); } }; // W a member of this set from the parameter
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:66: warning: '_It' is given by reference to const{{.*}}is kept here{{.*}}
int w7(int const &_x) { return CView(_x).m_r; } // C a temporary view used in one expression
void w8() { int Local = 1; CView View(Local); fg_KeepView(View); } // W a local kept through a view
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:59: warning: 'Local' ends with its scope, but what is kept here refers to it{{.*}}

// (g1') a local object that keeps a closure and runs it before the function returns: nothing leaves.
struct CSortedPerform { void f_Add(int _Key, DMibKeepsArgument NMib::NFunction::TCFunction<void ()> const &_fFunction); void f_Perform(); };
void w9(CS const &_p) { CSortedPerform Sorted; Sorted.f_Add(1, [&] { (void)_p.m_p; }); Sorted.f_Perform(); } // C

// (l) a coroutine closure awaited to completion where it is called doesn't leave: called where written and awaited,
// or kept in a local whose every call's result is awaited there; or given to a parameter declared
// DMibRunsGivenFunctionBeforeCompletion of a call whose result is awaited there (the callee side of that declaration
// is trusted, not verified).
template <typename tf_FFunction> NMib::NConcurrency::TCFuture<int> fg_ForEach(DMibRunsGivenFunctionBeforeCompletion tf_FFunction &&_fFunction) { _fFunction(); co_return 0; }
NMib::NConcurrency::TCFuture<int> a1(CS const &_p) { co_return co_await [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }(); } // C
NMib::NConcurrency::TCFuture<int> a2(CS const &_p) { auto fDo = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }; int R = co_await fDo(); co_return R + co_await fDo(); } // C every call awaited
NMib::NConcurrency::TCFuture<int> a3(CS const &_p) { auto fDo = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }; auto Future = fDo(); co_return co_await static_cast<NMib::NConcurrency::TCFuture<int> &&>(Future); } // W the result stored, awaited later
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:66: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
NMib::NConcurrency::TCFuture<int> a4(CS const &_p) { co_return co_await fg_ForEach([&]() { (void)_p.m_p; }); } // C before completion, awaited
NMib::NConcurrency::TCFuture<int> a5(CS const &_p) { auto Future = fg_ForEach([&]() { (void)_p.m_p; }); co_return co_await static_cast<NMib::NConcurrency::TCFuture<int> &&>(Future); } // W the result stored
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:80: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
void a6(CS const &_p) { (void)fg_ForEach([&]() { (void)_p.m_p; }); } // W the result dropped
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:43: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
// Decided over the local closures as one fixpoint: a closure called and awaited inside the body of another that doesn't
// leave doesn't leave either (a call from inside one that leaves makes it leave).
template <typename tf_FFunction> void fg_Leaves(tf_FFunction &&_fFunction) {}
NMib::NConcurrency::TCFuture<int> a7(CS const &_p) { auto fInner = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }; auto fOuter = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return co_await fInner(); }; co_return co_await fOuter() + co_await fInner(); } // C
NMib::NConcurrency::TCFuture<int> a8(CS const &_p) { int Local = 0; auto fA = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return Local + (_p.m_p ? 1 : 0); }; auto fB = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return co_await fA() + Local; }; auto fC = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return co_await fB() + co_await fA(); }; co_return co_await fC(); } // C three levels
NMib::NConcurrency::TCFuture<int> a9(CS const &_p) { auto fInner = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }; auto fOuter = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return co_await fInner(); }; fg_Leaves(fOuter); co_return co_await fOuter(); } // W the outer one leaves, so the inner one does
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:69: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:157: warning: 'fInner' ends with its scope{{.*}}
NMib::NConcurrency::TCFuture<int> a10(CS const &_p) { auto fInner = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }; auto fOuter = [&]() -> NMib::NConcurrency::TCFuture<int> { auto Future = fInner(); co_return co_await static_cast<NMib::NConcurrency::TCFuture<int> &&>(Future); }; co_return co_await fOuter(); } // W the inner result isn't awaited where it is called
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:70: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
NMib::NConcurrency::TCFuture<int> a11(CS const &_p) { auto fInner = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return _p.m_p ? 1 : 0; }; auto fOuter = [&]() -> NMib::NConcurrency::TCFuture<int> { fg_Leaves(fInner); co_return 0; }; co_return co_await fOuter(); } // W the inner one is given away from inside the outer
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:70: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}

// (m) DMibReturnsPart's own verification: a cast that keeps the object (removing const, to a base or a derived class,
// to its own bytes) is what the parameter names; whether const may be removed is malterlib-cast-away-const's question.
#define DMibCastsAwayConstHere [[clang::annotate("malterlib-casts-away-const")]]
struct CPartBase { int m_B = 0; };
struct CPartDerived : CPartBase { int m_V = 0; };
struct COtherPart { int m_O = 0; };
template <typename tf_CType> tf_CType &fg_RemoveQualifiers(DMibReturnsPart() DMibCastsAwayConstHere tf_CType const &_In) { return const_cast<tf_CType &>(_In); } // C
CPartDerived &m1(DMibReturnsPart() CPartDerived const &_x) { return fg_RemoveQualifiers(_x); } // C
CPartDerived const &m2(DMibReturnsPart() CPartBase const &_r) { return static_cast<CPartDerived const &>(_r); } // C
char const *m3(DMibReturnsPart() CPartDerived const &_r) { return reinterpret_cast<char const *>(&_r); } // C its own bytes
CPartDerived *m4(DMibReturnsPart() CPartDerived const *_p) { return const_cast<CPartDerived *>(_p); } // C
COtherPart const *m5(DMibReturnsPart() CPartDerived const &_r) { return reinterpret_cast<COtherPart const *>(&_r); } // W another object's bytes, also with the option off
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:73: warning: 'm5' is declared to return a part of what it is given (D{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:73: warning: 'm5' is declared to return a part of what it is given (D{{.*}}

// (n) DMibForwardsArgument on a parameter means for this rule what DMibReturnsPart() does (resultRefersToParameter):
// the result designates the argument (itself, a part of it, or what holds it).
CD const &n1(DMibForwardsArgument CD const &_r) { return _r; } // C given back as declared
CD const &n2(DMibForwardsArgument CD const &_x) { return n1(_x); } // C
CD const &n3(CD const &_x) { return n1(_x); } // W returns what n1 gives back of _x, not declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: '_x' is given by reference to const{{.*}}is returned here{{.*}}
void n4() { CD Local; g_p = &n1(Local); } // W a local kept through what is given back
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:29: warning: 'Local' ends with its scope{{.*}}

// (o) a closure made here capturing a local of the function by reference holds a view of it in a local holder: not
// kept by itself, also when the local is given to a call that gives it back elsewhere (a range-for's begin).
struct CEntity { int m_V = 0; };
int o1(CEntity &_Root) { NMib::NContainer::TCVector<int> Dependencies; NMib::NFunction::TCFunction<void (CEntity &_Entity)> fFindDependencies = [&](CEntity &_Entity) { (void)Dependencies; if (_Entity.m_V) fFindDependencies(_Entity); }; fFindDependencies(_Root); int R = 0; for (auto &Value : Dependencies) R += Value; return R; } // C
int o2(bool _b) { NMib::NContainer::TCVector<int> Lines; int nReplace = 0; auto fInitHash = [&](CS &o_Hash, bool _bX) { o_Hash.m_p = nullptr; (void)Lines; (void)nReplace; (void)_bX; }; CS Hash; fInitHash(Hash, _b); int R = 0; for (auto &Value : Lines) R += Value; return R; } // C

// (p) DMibReturnsPart() / DMibForwardsArgument mean the result is a part of, CONTAINS or HOLDS A VIEW OF what was
// given. In the callee: a class result by value made by a constructor keeping (DMibKeepsArgument) only parts or views
// of the declared sources, or the by-value parameter declared so moved into it, is as declared (both runs). At the
// caller: the result object keeps the argument; a temporary used in the full expression keeps it no longer, a local
// holder is judged by what is done with it, a closure given so doesn't leave by that alone.
template <typename tf_CLeft, typename tf_CRight> struct TCNode
{
	TCNode(DMibKeepsArgument tf_CLeft const &_Left, DMibKeepsArgument tf_CRight const &_Right) : m_Left(_Left), m_Right(_Right) {}
	DMibReturnsPart() TCNode<TCNode, TCNode> operator * () const { return TCNode<TCNode, TCNode>(*this, *this); } // C a node viewing the object itself (also a "handle": it has `*`)
	tf_CLeft const &m_Left;
	tf_CRight const &m_Right;
};
struct CExpr
{
	DMibReturnsPart() TCNode<CExpr, CExpr> operator == (DMibReturnsPart() CExpr const &_Other) const { return TCNode<CExpr, CExpr>(*this, _Other); } // C two sources, each viewed
	DMibReturnsPart() TCNode<CExpr, CExpr> operator * () const { return TCNode<CExpr, CExpr>(*this, *this); } // C
	DMibReturnsPart() TCNode<CExpr, CExpr> f_Other(CExpr const &_Other) const { return TCNode<CExpr, CExpr>(*this, _Other); } // W _Other isn't declared (the kept rule: TCNode's keeping parameters name template parameters, so by (e) they keep a copy of a CExpr, nothing)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:85: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:85: warning: 'f_Other' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	DMibReturnsPart() TCNode<CExpr, CExpr> f_Static() const { static CExpr s_Expr; return TCNode<CExpr, CExpr>(*this, s_Expr); } // C what has static storage
	int m_V = 0;
};
struct CPosition { int const *m_p = nullptr; int operator * () const { return *m_p; } DMibReturnsPart() CPosition f_Next() const { return CPosition{m_p + 1}; } }; // W a position, neither the object nor a view of it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:139: warning: 'f_Next' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:139: warning: 'f_Next' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
template <typename tf_CType> struct TCHolds { TCHolds(DMibKeepsArgument tf_CType _Lambda) : m_Lambda(_Lambda) {} bool f_Eval() const { return m_Lambda(); } tf_CType m_Lambda; };
template <typename tf_CType> TCHolds<tf_CType> fg_Hold(DMibReturnsPart() tf_CType _Value) { return TCHolds<tf_CType>(_Value); } // C the parameter moved into the result
template <typename tf_CType> TCHolds<tf_CType> fg_HoldUndeclared(tf_CType _Value) { return TCHolds<tf_CType>(_Value); }
template <typename tf_CType> void fg_KeepHolder(DMibKeepsArgument tf_CType const &_Holder);
bool p1(CS const &_p) { return fg_Hold([&]() { return _p.m_p != nullptr; }).f_Eval(); } // C used in the full expression
bool p2(CS const &_p) { auto Holder = fg_Hold([&]() { return _p.m_p != nullptr; }); return Holder.f_Eval(); } // C a local holder, only read
void p3(CS const &_p) { auto Holder = fg_Hold([&]() { return _p.m_p != nullptr; }); fg_KeepHolder(Holder); } // W the holder given to a keeping parameter
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:99: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
auto p4(CS const &_p) { return fg_Hold([&]() { return _p.m_p != nullptr; }); } // W returned
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:40: warning: '_p' is given by reference to const{{.*}}is returned here{{.*}}
void p5(CS const &_p) { static auto s_Holder = fg_Hold([&]() { return _p.m_p != nullptr; }); (void)s_Holder; } // W kept in a static
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:56: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
bool p6(CS const &_p) { return fg_HoldUndeclared([&]() { return _p.m_p != nullptr; }).f_Eval(); } // W not declared: the closure leaves
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: '_p' is given by reference to const{{.*}}is kept here{{.*}}
bool p7() { CS Local; static auto s_Holder = fg_Hold([&]() { return Local.m_p != nullptr; }); return s_Holder.f_Eval(); } // W a local kept in a static
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:54: warning: 'Local' ends with its scope, but what is kept here refers to it{{.*}}
bool p8(CExpr const &_x) { CExpr Local; return (Local == _x).m_Left.m_V == 0; } // C a temporary node read in the full expression
TCNode<CExpr, CExpr> p9(CExpr const &_x) { CExpr Local; return Local == _x; } // W a node viewing a local and the parameter, returned
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:64: warning: 'Local' ends with its scope{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:73: warning: '_x' is given by reference to const{{.*}}is returned here{{.*}}
// Several sources: each return a part of one of them; the caller's result designates every argument so declared.
struct CTypeNode { CTypeNode const *m_pUser = nullptr; int m_V = 0; };
struct CTypeRegistry
{
	DMibReturnsPart() CTypeNode const *f_Lookup(CTypeNode const *_pType) const { return &m_Types[_pType->m_V & 3]; }
	DMibReturnsPart() CTypeNode const *f_Canonical(DMibReturnsPart() CTypeNode const *_pType) const { auto pType = _pType; while (pType->m_pUser) pType = f_Lookup(pType); return pType; } // C the parameter or a lookup in the object
	CTypeNode const *f_OneSource(DMibReturnsPart() CTypeNode const *_pType) const { if (_pType->m_V) return &m_Types[0]; return _pType; } // W the object isn't declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:106: warning: 'f_OneSource' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:106: warning: 'f_OneSource' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	CTypeNode m_Types[4];
};
inline CTypeNode const *g_pTypeNode = nullptr;
void p10(CTypeRegistry const &_Registry) { CTypeNode Local; g_pTypeNode = _Registry.f_Canonical(&Local); } // W both arguments kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:75: warning: 'Local' ends with its scope{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-2]]:75: warning: '_Registry' is given by reference to const{{.*}}is kept here{{.*}}
// A by-value parameter whose type names a template parameter, declared so: of every instantiation, also one whose
// closure captures nothing (nothing to give back, no misuse); a by-value parameter of a type that carries nothing,
// written so, is a misuse (both runs).
bool p11() { return fg_Hold([&]() { return 1 + 1 == 2; }).f_Eval(); } // C
bool p12() { int Local = 1; return fg_Hold([=]() { return Local == 1; }).f_Eval(); } // C
int p13(DMibReturnsPart() int _Value) { return _Value; } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:31: warning: '_Value' is declared to be what 'p13' returns a part of (DMibReturnsPart), but it is 'int' by value, which what is returned can't be part of; take it by pointer or reference [malterlib-actor-phase]
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:31: warning: '_Value' is declared to be what 'p13' returns a part of (DMibReturnsPart), but it is 'int' by value{{.*}}
// A lambda's parameter declared so is a declaration like any function's: its callers' results designate the argument.
char const *p14(CS const &_p) { auto fGet = [](DMibReturnsPart() CS const &_Source) -> char const * const * { return &_Source.m_p; }; return *fGet(_p); } // C a pointer value read out
char const *const *p15(CS const &_p) { auto fGet = [](DMibReturnsPart() CS const &_Source) -> char const * const * { return &_Source.m_p; }; return fGet(_p); } // W returned, not declared
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:149: warning: '_p' is given by reference to const{{.*}}is returned here{{.*}}
inline char const *const *g_ppChar = nullptr;
void p16() { CS Local; auto fGet = [](DMibReturnsPart() CS const &_Source) -> char const * const * { return &_Source.m_p; }; g_ppChar = fGet(Local); } // W a local kept through it
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:137: warning: 'Local' ends with its scope{{.*}}
// The object of a member function declared DMibReturnsPart() (the object form) is given back as a parameter declared so
// is, by one path: a local's part kept through it. A callee that declares where its result comes from gives back nothing
// of an argument it doesn't name: a map's key, forwarded or converted (K2 through a conversion).
struct CPartOf { int m_x = 0; DMibReturnsPart() int const &f_Part() const { return m_x; } };
void q1() { CPartOf Local; g_pInt = &Local.f_Part(); } // W the local's part kept (not reported before: the object wasn't given back)
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:37: warning: 'Local' ends with its scope{{.*}}
void q2(CPartOf const &_x) { g_pInt = &_x.f_Part(); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:39: warning: '_x' is given by reference to const{{.*}}is kept here{{.*}}
struct CKey { CKey(char const *_pName); bool operator < (CKey const &) const; };
template <typename t_CKey, typename t_CValue> struct TCLookup
{
	template <typename tf_CKey> DMibReturnsPart() t_CValue &f_Get(tf_CKey &&_Key);
	template <typename tf_CKey> t_CValue &operator [] (tf_CKey &&_Key);
};
struct CMeasureStats { int m_V = 0; };
struct CMeasure
{
	TCLookup<CKey, CMeasureStats> mp_Stats;
	CMeasureStats *mp_pActive = nullptr;
	void f_Forwarded(char const *_pName) { mp_pActive = &mp_Stats.f_Get(_pName); } // C the key isn't named by the declaration
	void f_Converted(char const *_pName) { mp_pActive = &mp_Stats.f_Get(CKey(_pName)); } // C
	void f_Undeclared(char const *_pName) { mp_pActive = &mp_Stats[_pName]; } // W a subscript that doesn't declare its result's sources may give back what its key refers to; declared as f_Get is, C
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:55: warning: '_pName' is given by pointer to const{{.*}}is kept here{{.*}}
};
// Only what can carry a view keeps, on the parameter's and the local's path alike: a number copied by a by-value
// range-for out of a parameter's container, or a count a call gives of a local, stored where it outlives them.
struct CPiece { unsigned long m_iOffset = 0; };
void r1(NMib::NContainer::TCVector<unsigned long> const &_Cuts, NMib::NContainer::TCVector<CPiece> &o_Pieces) { unsigned long iStart = 0; for (auto iCut : _Cuts) { CPiece Piece; Piece.m_iOffset = iStart; o_Pieces.f_Insert(Piece); iStart = iCut; } CPiece Piece; Piece.m_iOffset = iStart; o_Pieces.f_Insert(Piece); } // C
struct CBatch { unsigned long f_GetLen() const; };
struct CBatchIt { DMibReturnsPart() CBatch &operator * () const; };
CBatchIt fg_GetBatch();
void r2(NMib::NContainer::TCMap<int, unsigned long> &o_Remaining) { auto iBatch = fg_GetBatch(); unsigned long nBatch = (*iBatch).f_GetLen(); o_Remaining[1] = nBatch; } // C a count stored through a subscript
inline unsigned long const *g_pLen = nullptr;
struct CLen { unsigned long m_Len = 0; DMibReturnsPart() unsigned long const &f_Len() const { return m_Len; } };
void r3() { CLen Local; g_pLen = &Local.f_Len(); } // W its address kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:34: warning: 'Local' ends with its scope{{.*}}
inline unsigned long g_Len = 0;
void r4() { CLen Local; g_Len = Local.f_Len(); } // C its value
// A pointer to a part of an object stored into a part of that same object keeps nothing beyond it, also through
// declared accessors (a callee that declares where its result comes from gives that or null, nothing else); and the
// element of another local moved into it is its own then.
template <typename t_CValue> struct TCSVec { TCSVec(); TCSVec(TCSVec &&_Other); TCSVec &operator = (TCSVec &&_Other); DMibReturnsPart() t_CValue &operator [] (int _i); DMibOwnedPart t_CValue *m_pData = nullptr; };
template <typename t_CType> t_CType *begin(DMibReturnsPart() TCSVec<t_CType> &_Vec);
template <typename t_CType> t_CType *end(DMibReturnsPart() TCSVec<t_CType> &_Vec);
template <typename t_CKey, typename t_CValue> struct TCSMap { DMibReturnsPart() t_CValue &operator [] (t_CKey const &_Key); };
template <typename t_CType> struct TCSShared { DMibReturnsPart() t_CType *operator -> () const; DMibReturnsPart() t_CType &operator * () const; t_CType *m_p = nullptr; };
struct CSAsset { int m_V = 0; };
struct CSRelease { TCSVec<CSAsset> m_Assets; };
struct CSReleaseAsset { CSAsset const *m_pSource = nullptr; };
struct CSOutRelease { CSRelease m_Release; TCSMap<int, CSReleaseAsset> m_ReleaseAssets; };
struct CSCached { TCSMap<int, CSOutRelease> m_Releases; };
TCSShared<CSCached> fg_GetCache();
TCSVec<CSRelease> fg_GetReleases();
void s1() { auto pOut = fg_GetCache(); auto Releases = fg_GetReleases(); auto &OutReleases = pOut->m_Releases; for (auto &Release : Releases) { auto &OutRelease = OutReleases[1]; OutRelease.m_Release = static_cast<CSRelease &&>(Release); for (auto &Asset : OutRelease.m_Release.m_Assets) OutRelease.m_ReleaseAssets[Asset.m_V].m_pSource = &Asset; } } // C
void s2() { CSOutRelease Out; Out.m_ReleaseAssets[0].m_pSource = &Out.m_Release.m_Assets[0]; } // C the same object
inline CSAsset const *g_pAsset = nullptr;
void s3() { auto pOut = fg_GetCache(); g_pAsset = &(*pOut).m_Releases[0].m_Release.m_Assets[0]; } // W kept beyond the local owner
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:51: warning: 'pOut' ends with its scope{{.*}}
// What a slot holds, returned through a conversion to another pointer to the same address (Hash_BoringSSL.hpp:17): as
// declared (both runs); the slot itself reinterpreted as another type's is not.
struct CDigest { int m_V = 0; };
CDigest const *t1(DMibReturnsPart() void * const &_pContext) { return static_cast<CDigest const *>(_pContext); } // C
CDigest const *t2(DMibReturnsPart() CDigest * const &_pContext) { return _pContext; } // C a pointer to const of it
CDigest *&t3(DMibReturnsPart() void *&_pContext) { return reinterpret_cast<CDigest *&>(_pContext); } // W the slot as another type's
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:59: warning: 't3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:59: warning: 't3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
