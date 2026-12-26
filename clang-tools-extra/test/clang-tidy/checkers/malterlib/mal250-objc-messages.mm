// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -fobjc-exceptions -I %S/Inputs
// RUN: clang-tidy %s -checks='-*,malterlib-actor-phase' -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -std=c++23 -x objective-c++ -fobjc-abi-version=2 -fobjc-arc -fblocks -fobjc-exceptions -I %S/Inputs 2>&1 | FileCheck --allow-empty --check-prefix=OFF %s
// OFF-NOT: {{warning|error}}:

// A message send is a call of the method that is named: its declaration decides what is kept or given back of an argument (7.4),
// that of the interface, a category, a protocol or a method it overrides; a property keeps what it is set to. A parameter to const
// that declares nothing is trusted, and judged in the method's own body (7.2).

#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#define KEEPS DMibKeepsArgument
#define PART DMibReturnsPart()
#define RUNS DMibRunsGivenFunctionInPlace
struct CLook { CLook(); CLook(KEEPS int const &_r); int const *m_p; }; struct CText { CText(); CText(CText const &); CText &operator = (CText const &); ~CText(); char *m_p; }; char *fg_Bytes(int *_p); struct CObj { int m_n; int const *m_p; ~CObj(); };
int const *g_p; int g_n; CLook g_l; void fg_Use(int const *_p); typedef void (^FB)(); FB g_f; CLook fg_Look(PART int const &_r); CLook fg_AnyL(CObj &_o); int *fg_Any(int &_r); void fg_AnyV(CLook _l); void fg_KeepV(KEEPS CLook _l); void fg_KeepP(KEEPS int const *_p);
@protocol PR - (void)prKeep:(int const &) KEEPS _r; - (void)prNone:(int const &)_r; @end
__attribute__((objc_root_class)) @interface CO <PR> { @public int const *m_p; int m_n; } @property int const *Prop; @property int Num; @property (nonatomic) CText Text; @property CText *pText; @property (copy) FB Hand; - (char *)bytes:(int *)_p; @property (readonly) int const *Read; @property (nonatomic) CLook Look;
- (void)keep:(int const &) KEEPS _r; - (void)keepP:(int const *) KEEPS _p; - (CLook)lookSeen:(int const &) PART _r; - (void)keepV:(CLook) KEEPS _v; - (void)noneV:(CLook)_v; - (int *)any:(int &)_r; - (CLook)look:(int const &) PART _r; - (CLook)anyL:(CObj &)_o; - (int const *)get; - (CO *)copy_; - (void)more:(int)_n, ...; - (void)overridden:(int const &)_r; - (void)setHandle:(int const *)_p;
@end
@interface CS : CO - (void)overridden:(int const &) KEEPS _r; @end
@interface CO (Cat) - (void)cat:(int const &) KEEPS _r; @end
void s01(CO *_o) { int L = 1; _o.Prop = &L; } // W a property keeps what it is set to
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s02(CO *_o) { int L = 1; _o.Num = L; } // C
void s03(CO *_o) { int L = 1; [_o setProp:&L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s04(CO *_o) { int L = 1; [_o prKeep:L]; } // W by the protocol
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s05(CO *_o) { int L = 1; [_o prNone:L]; } // C
void s06(id<PR> _o) { int L = 1; [_o prKeep:L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s07(CO *_o) { int L = 1; [_o keepP:&L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s08(CO *_o) { int L = 1; [_o keepV:fg_Look(L)]; } // W what the view refers to
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s09(CO *_o) { int L = 1; [_o noneV:fg_Look(L)]; } // C
int *s10(CO *_o) { int L = 1; return [_o any:L]; } // W it can give it back
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
CLook s11(CO *_o) { int L = 1; return [_o look:L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void s12(CO *_o) { int L = 1; g_l = [_o look:L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s13(CO *_o) { int L = 1; CLook l = [_o look:L]; fg_Use(l.m_p); } // C
void s15(CO *_o) { int L = 1; [_o cat:L]; } // W by a category
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s16(CS *_o) { int L = 1; [_o overridden:L]; } // W its own declaration
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s17(CO *_o) { int L = 1; [_o overridden:L]; } // C as declared where it is named
void s18(CO *_o) { int L = 1; [_o more:1, &L]; } // C past the parameters
void s19(CO *_o) { [_o keep:5]; } // W a temporary
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void s20(CO *_o) { int L = 1; [_o keep:L ? g_n : g_n]; } // C
void s21(CO *_o) { int L = 1; [[_o copy_] keep:L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s22(CO *_o) { int const *p; { int L = 1; p = [_o any:L]; } fg_Use(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void s23(CO *_o) { int L = 1; _o->m_p = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
void s24(CO *_o) { int L = 1; _o.Look = fg_Look(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s25(CO *_o) { _o.Prop = &g_n; [_o keep:g_n]; } // C
void s26(CO *_o) { int L = 1; int const *p = _o.Prop = &L; fg_Use(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
CLook s27(CO *_o) { CLook l = [_o look:g_n]; return l; } // C
CLook s28(CO *_o) { int L = 1; CLook l = [_o look:L]; return l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
struct CIn { CLook m_l; CIn(CO *_o, int const &_r) : m_l([_o look:_r]) { } }; // W kept in a member
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
CLook s30(CO *_o) { return [_o look:5]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
CLook s31(CO *_o) { CLook l; { int L = 1; l = [_o look:L]; } return l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but what refers to it is kept here in 'l', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:69: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
struct CIp { CLook m_l; CIp(int const &_r) : m_l(fg_Look(_r)) { } }; // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
CLook t20() { return fg_Look(5); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:30: warning: a temporary made in this function ends with its full expression, but a view of it is returned here; keep it only in what ends no later, or give what i{{.*}}
void t21() { fg_KeepP(&(int const &)5); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: a temporary made in this function ends with its full expression, but a view of it is kept here (stored where it can be read after that); keep it only {{.*}}
void s32(CO *_o) { CText L; _o.Text = L; } // C a copy
void s33(CO *_o) { CText L; _o.pText = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void s34(CO *_o) { _o.Text = CText(); } // C
void s35(CO *_o) { FB f = ^{ }; _o.Hand = f; int L = 1; int const *q = &L; _o.Hand = ^{ fg_Use(q); }; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (stored where i{{.*}}
char *s36(CO *_o) { int L = 1; return [_o bytes:&L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
char *t22() { int L = 1; return fg_Bytes(&L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:33: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
void t10() { int L = 1; [&] { return fg_Any(L); }(); } // C
int *t11() { int L = 1; return fg_Any(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is returned here; keep it on{{.*}}
CLook t12() { int L = 1; return fg_Look(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void t13() { int L = 1; g_l = fg_Look(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void t15() { int L = 1; fg_KeepV(fg_Look(L)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void t16() { int L = 1; fg_AnyV(fg_Look(L)); } // C
void t17() { int const *p; { int L = 1; p = fg_Any(L); } fg_Use(p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'L''s and can be read after 'L' ends; keep {{.*}}
void t18() { int L = 1; fg_KeepP(&L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
@implementation CO
@synthesize Prop; @synthesize Num; @synthesize Text; @synthesize pText; @synthesize Hand; @synthesize Read; @synthesize Look;
- (CO *)copy_ { return self; }
- (CLook)lookSeen:(int const &)_r { return CLook(_r); } // C declared so
- (CLook)look:(int const &)_r { CLook l(_r); return l; } // C
- (CLook)anyLook:(int const &)_r { return CLook(_r); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is returned here; declare it DMibRetur{{.*}}
- (int const *)get { return m_p; } // C
- (int const *)getN { return &m_n; } // C a part of the object
- (void)prKeep:(int const &)_r { m_p = &_r; } // C declared in the protocol
- (void)prNone:(int const &)_r { m_p = &_r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
- (void)keep:(int const &)_r { m_p = &_r; } // C
- (void)cat:(int const &)_r { m_p = &_r; } // C declared in the category
- (void)overridden:(int const &)_r { m_p = &_r; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
- (void)setHandle:(int const *)_p { m_p = _p; } // W no property
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: '_p' is given by pointer to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be rea{{.*}}
- (void)noneV:(CLook)_v { g_l = _v; } // C its content isn't asked (R325 (b)), as of a function
@end
// A callee whose body is in sight and one that is only declared have the same answer (R323).
@interface CP2 : CO - (void)keepDeclared:(int const &) KEEPS _r; - (void)keepSeen:(int const &) KEEPS _r; - (void)lookDeclared:(int const &)_r; - (void)lookSeen:(int const &)_r; - (int const *)partDeclared:(int const &) PART _r; - (int const *)partSeen:(int const &) PART _r; @end
@implementation CP2
- (void)keepSeen:(int const &)_r { g_p = &_r; } // C declared so
- (void)lookSeen:(int const &)_r { g_p = &_r; } // W here, not at the callers
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the call, but what it designates is kept here (stored where it can be r{{.*}}
- (int const *)partSeen:(int const &)_r { return &_r; } // C declared so
@end
void u_keepDeclared(CP2 *_o) { int L = 1; [_o keepDeclared:L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:60: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void u_keepSeen(CP2 *_o) { int L = 1; [_o keepSeen:L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); keep there {{.*}}
void u_lookDeclared(CP2 *_o) { int L = 1; [_o lookDeclared:L]; } // C
void u_lookSeen(CP2 *_o) { int L = 1; [_o lookSeen:L]; } // C
void u_partDeclared(CP2 *_o) { int L = 1; g_p = [_o partDeclared:L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
void u_partSeen(CP2 *_o) { int L = 1; g_p = [_o partSeen:L]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but what a call gives back of it by its declaration (a parameter declared DMibReturnsPart() or DMibForwardsArgument, a forwar{{.*}}
