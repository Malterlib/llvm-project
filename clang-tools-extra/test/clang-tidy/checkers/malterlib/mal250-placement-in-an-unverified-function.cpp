// The names rule N2 in the body of a function declared DMibUnverified (R435, 10.2.2): what a placement new makes there is not reported as made again, a contract with the caller. All else stays judged.
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --check-prefixes=CHECK --implicit-check-not='{{warning|error}}:'
// RUN: clang-tidy --checks='-*,malterlib-actor-phase' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --check-prefixes=CHECK,KEPT --implicit-check-not='{{warning|error}}:'
#include "malterlib-async-destroy.h"
#include "malterlib-actor-phase.h"
#define DMibUnverified_ [[clang::annotate("malterlib-unverified")]]
void *operator new(__SIZE_TYPE__, void *_p) noexcept; void *fg_Raw(__SIZE_TYPE__); void fg_K(void *); template <typename F> void fg_Kept(F _f) { fg_K(new F(_f)); }
struct CMemory { [[gnu::malloc]] void *f_Get() const; void f_Claim(); void *m_pMemory; }; struct CAlloc { CMemory f_Alloc(__SIZE_TYPE__); };
struct CApp : CActor { DMibActorEntries(Destroy) TCMap<int, int> mp_M; CApp(); CApp(int); };
// right: the framework's form
template <typename T, typename A, typename... P> DMibUnverified_ T *fg_Make(A &&_A, P &&...p_P) { auto Memory = _A.f_Alloc(sizeof(T)); auto pReturn = new (Memory.f_Get()) T(static_cast<P &&>(p_P)...); Memory.f_Claim(); return pReturn; } template CApp *fg_Make<CApp, CAlloc &, int>(CAlloc &, int &&);
// KEPT: :[[@LINE-1]]:227: warning: 'Memory' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it only in what ends no later than 'Memory' [malterlib-actor-phase]
// right: in bytes a parameter gives, the contract with the caller
DMibUnverified_ CApp *fg_n1(void *_p) { return new (_p) CApp; }
// right: in a closure that runs in place, which is part of the body
DMibUnverified_ CApp *fg_n2(void *_p) { return [&] { return new (_p) CApp; }(); }
// right: declared so on the first declaration
DMibUnverified_ CApp *fg_n3(void *_p); CApp *fg_n3(void *_p) { return new (_p) CApp; }
// right: in the body of a constructor
struct CN4 { DMibUnverified_ CN4(void *_p) { new (_p) CApp; } }; void fg_n4(void *_p) { CN4 o(_p); }
// right: in a closure that is called where it is written, a generic one
DMibUnverified_ CApp *fg_n5(void *_p) { return [&](auto _i) { return new (_p) CApp(_i); }(1); }
// right: in an explicit specialization that has the word itself
template <typename T> T *fg_n6(void *_p) { return nullptr; } template <> DMibUnverified_ CApp *fg_n6<CApp>(void *_p) { return new (_p) CApp; }
// wrong: in a constructor's initializer, which is not its body
struct CN7 { CApp *m_p; DMibUnverified_ CN7(void *_p) : m_p(new (_p) CApp) { } };
// CHECK: :[[@LINE-1]]:61: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: in a member's default initializer
extern void *g_p; struct CN8 { CApp *m_p = new (g_p) CApp; DMibUnverified_ CN8() { } };
// CHECK: :[[@LINE-1]]:44: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: an explicit specialization without the word
template <typename T> DMibUnverified_ T *fg_n9(void *_p) { return nullptr; } template <> CApp *fg_n9<CApp>(void *_p) { return new (_p) CApp; }
// CHECK: :[[@LINE-1]]:127: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: the word only on the definition: a misuse, and it credits nothing
CApp *fg_n10(void *_p); DMibUnverified_ CApp *fg_n10(void *_p) { return new (_p) CApp; }
// CHECK: :[[@LINE-1]]:47: warning: 'fg_n10' is declared so that its body isn't verified (DMibUnverified) here, but not where it is first declared, so it credits nothing and the body is verified; declare it so there [malterlib-actor-phase]
// CHECK: :[[@LINE-2]]:73: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: the word only on the definition of a member function
struct CN11 { CApp *f(void *_p); }; DMibUnverified_ CApp *CN11::f(void *_p) { return new (_p) CApp; }
// CHECK: :[[@LINE-1]]:65: warning: 'f' is declared so that its body isn't verified (DMibUnverified) here, but not where it is first declared, so it credits nothing and the body is verified; declare it so there [malterlib-actor-phase]
// CHECK: :[[@LINE-2]]:86: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: a closure that is called by its name
DMibUnverified_ CApp *fg_n12(void *_p) { auto f = [&] { return new (_p) CApp; }; return f(); }
// CHECK: :[[@LINE-1]]:64: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// KEPT: :[[@LINE-2]]:89: warning: '_p' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forward) is returned here; keep that result only in local variables, or give the call what outlives the result [malterlib-actor-phase]
// wrong: the same without the word
CApp *fg_n13(void *_p) { return new (_p) CApp; }
// CHECK: :[[@LINE-1]]:33: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: a closure that is kept is a body of its own
DMibUnverified_ void fg_n14(void *_p) { fg_Kept([_p] { new (_p) CApp; }); }
// CHECK: :[[@LINE-1]]:56: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: so is a member function of a local class
DMibUnverified_ CApp *fg_n15(void *_p) { struct CIn { static CApp *fs(void *_q) { return new (_q) CApp; } }; return CIn::fs(_p); }
// CHECK: :[[@LINE-1]]:90: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: a function that an unverified one calls
static CApp *fg_Inner(void *_p) { return new (_p) CApp; } DMibUnverified_ CApp *fg_n16(void *_p) { return fg_Inner(_p); }
// CHECK: :[[@LINE-1]]:42: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is made again by a placement new here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: the rest of N2: ended
DMibUnverified_ void fg_n17(CApp *_p) { _p->~CApp(); }
// CHECK: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is ended here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: the rest of N2: deleted
DMibUnverified_ void fg_n18(CApp *_p) { delete _p; }
// CHECK: :[[@LINE-1]]:41: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is ended by delete here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: the rest of N2: the object given as the bytes it is made again in
DMibUnverified_ CApp *fg_n19(CApp *_p) { return new (_p) CApp; }
// CHECK: :[[@LINE-1]]:54: warning: 'mp_M' is declared to lose entries only in Destroy, but what holds it is converted to an address of no class here without the authority of those phases on its own object (names rule N2) [malterlib-actor-phase]
// wrong: the rest of the collection rule: a removal
DMibUnverified_ CApp *fg_n20(CApp &_o, void *_p) { _o.mp_M.f_Clear(); return new (_p) CApp; }
// CHECK: :[[@LINE-1]]:52: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a) [malterlib-actor-phase]
// wrong: a caller that removes beside the call
void fg_n21(CApp *_p) { CAlloc A; CApp *p = fg_Make<CApp>(A, 1); p->mp_M.f_Clear(); _p->mp_M.f_Clear(); }
// CHECK: :[[@LINE-1]]:66: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a) [malterlib-actor-phase]
// CHECK: :[[@LINE-2]]:85: warning: 'mp_M' is declared to lose entries only in Destroy, but it loses or moves entries by 'f_Clear' here without the authority of those phases on its own object (names rule N1a) [malterlib-actor-phase]
