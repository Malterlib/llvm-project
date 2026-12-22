// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Which pointer results of an undeclared call are no view of an integer it is given by reference or pointer (R67, R68). Only a
// pointer to ANOTHER object type that can't be that integer nor carry its address, and only of a WHOLE local integer: not
// `void`, not a character or byte type, not the same integer type up to cv and signedness (an enumeration as its underlying
// type, an `_Atomic` as its value), not a pointer at any depth, not a class with a virtual function or virtual base, not a
// class that can carry such a pointer; and not of a member, an element or a decayed array of a local (a container-of or a
// function placing an object in a buffer gives the local back). W: reported, C: clean. "limit R68": silent, not seen.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
namespace std { enum class byte : unsigned char {}; template <typename T> struct span { T *p; unsigned long n; }; template <typename T> struct atomic { T v; }; }
using umint = unsigned long; using uptr = __UINTPTR_TYPE__; using CVoidAlias = void; typedef char CCharAlias; using CByteAlias = std::byte; enum class EI : int { a }; enum EU { b }; 
struct CFoo { int m_V; CFoo *m_pNext; int m_Arr[4]; }; struct CPtr { int *m_p; }; struct CBase1 : CPtr {}; struct CArr { int *m_ap[2]; }; struct CNested { struct { CArr m_a; } m_n; }; struct CDeep { CPtr *m_p; }; struct CImpl { virtual void f(); }; struct CEr { CImpl *m_p; }; struct CPlainN { long m_n; uptr m_Addr; }; template <typename T> struct TCRes { T m_t; }; struct CRefM { int &m_r; }; struct CFnP { void (*m_pf)(); void *m_pCtx; }; struct CMem { int CFoo::*m_pm; }; union UU { int *p; long n; }; struct CU { UU m_u; }; struct CLb { decltype([] {}) m_l; };
template <typename T> inline T g_k{}; void fg_KeepIt(DMibKeepsArgument void const *_p);
#define T2(N, R) R fp_##N(int *); R fr_##N(int &); void N##p() { int x = 1; g_k<R> = fp_##N(&x); }
#define T1(N, R) R gr_##N(int &);
T2(t01, CVoidAlias *) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t01r() { int x = 1; g_k<CVoidAlias *> = fr_t01(x); } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
T2(t02, CCharAlias const *) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t03, CByteAlias *) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t04, int const volatile *) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t05, CBase1 *) // W a base that holds one
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t06, CArr *) // W a member array
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t07, CNested *) // W nested
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t08, std::span<int> *) // W a view class
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t09, CRefM *) // W a reference member
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t10, CFnP *) // W a context pointer
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t11, CU *) // W a union
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t12, TCRes<int *> *) // W a template class
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t13, int **) // W a pointer to a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t13r() { int x = 1; g_k<int **> = fr_t13(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t14, void **) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t15, void const *const *) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t16, CDeep *) // limit R68: a carrier one pointer further away (a class holding a pointer to a class holding the pointer), silent
T2(t17, CEr *) // W type erased through a pointer to a class with a virtual function
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t18, EI *) // W an enumeration over the integer
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
EI *fe_19(int &); int *fe_20(EI &); void t19() { EI x{}; g_k<int *> = fe_20(x); } // W the integer of an enumeration
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
T2(t20, uptr *) // limit R68: an integer type that can hold an address, silent
T2(t21, _Atomic(int) *) // W
// CHECK-MESSAGES: :[[@LINE-1]]:1: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
static_assert(sizeof(std::atomic<int>) > 0);
T2(t22, std::atomic<int> *) // C: another class holding the integer by value
T2(t23, CPlainN *) // C
T2(t24, CFoo *) // C
void (*ff_25(int &))(); void t25() { int x = 1; g_k<void (*)()> = ff_25(x); } // C
using PA = int (*)[4]; T2(t26, PA) // W
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
CFoo *fg_Owner(int &_Member); CFoo *fg_OwnerP(int *_pMember); void t27() { CFoo L{}; g_k<CFoo *> = fg_Owner(L.m_V); } // W the object the integer is a member of
// CHECK-MESSAGES: :[[@LINE-1]]:100: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t28() { CFoo L{}; g_k<CFoo *> = fg_OwnerP(&L.m_V); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t29() { CFoo L[2]{}; g_k<CFoo *> = fg_OwnerP(&L[1].m_Arr[2]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
CFoo *fg_InBuf(unsigned char &_First); CFoo *fg_InBufC(char &_First); CFoo *fg_InBufI(int *_p); void t30() { alignas(8) unsigned char B[64]; g_k<CFoo *> = fg_InBuf(B[0]); } // W a buffer given by its first byte
// CHECK-MESSAGES: :[[@LINE-1]]:156: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t31() { char B[64]; g_k<CFoo *> = fg_InBufC(*B); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t32() { int B[64]; g_k<CFoo *> = fg_InBufI(B); } // W a buffer of integers
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'B' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
umint &fg_Ref(umint &); CFoo &fg_RefF(umint &); void t33() { umint x = 1; g_k<umint *> = &fg_Ref(x); } // W a reference result
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t34() { umint x = 1; g_k<CFoo *> = &fg_RefF(x); } // W (a reference result is not exempted)
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
uptr fg_Num(int &); uptr fg_NumP(int *); void t35() { int x = 1; g_k<uptr> = fg_Num(x); g_k<uptr> = fg_NumP(&x); } // C: a number, not a pointer
std::span<int> fg_Span(int &); CPtr fg_PtrV(int *); void t36() { int x = 1; g_k<int *> = fg_Span(x).p; } // W a view by value
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t37() { int x = 1; g_k<CPtr> = fg_PtrV(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'x' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
template <typename T> T *fg_Tpl(int *); template <typename T> T *fg_TplR(int &); void t38() { int x = 1; g_k<void *> = fg_Tpl<void>(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t39() { int x = 1; g_k<char const *> = fg_TplR<char const>(x); } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
template <typename T> void fg_T40() { T x{}; g_k<T *> = fg_Tpl<T>((int *)&x); } void t40() { fg_T40<int>(); } // body W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
auto fg_Auto(int *) -> decltype((void *)nullptr); void t41() { int x = 1; g_k<void *> = fg_Auto(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t42() { umint x = 1; void *fz(umint &); g_k<void *> = fz(x); } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
void t43() { int x = 1; void const *fc(int const &); g_k<void const *> = fc(x); } // C by reference to const: the declaration decides
void t44() { int x = 1; void const *fcp(int const *); g_k<void const *> = fcp(&x); } // C the same by pointer to const
void t45() { int x = 1; int const *fcr(DMibReturnsPart() int const &); g_k<int const *> = fcr(x); } // W declared
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'x' ends with its scope, but what a call gives back of it by its declaration (a param{{.*}}
void const *fv(int const &_r) { return &_r; } void t46() { int x = 1; g_k<void const *> = fv(x); } // W in fv's body
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the ca{{.*}}
struct CM { void *f_M(int &); static void *fs_M(int *); void *operator () (int &); void *operator [] (int &); }; void t47(CM &_m) { int x = 1; g_k<void *> = _m.f_M(x); } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
void t48(CM &_m) { int x = 1; g_k<void *> = _m(x); } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
void t49(CM &_m) { int x = 1; g_k<void *> = _m[x]; } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
void t50() { bool b = true; void *fb(bool &); g_k<void *> = fb(b); } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
void t51() { double d = 1; void *fd(double *); g_k<void *> = fd(&d); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'd' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t52() { char c = 1; void *fch(char *); g_k<void *> = fch(&c); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'c' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void t53() { int x = 1; void *fx(int &); void *p = fx(x); g_k<void *> = p; } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
void *t54() { int x = 1; void *fx(int &); return fx(x); } // C (R221: as on the pushed head; a function that returns the bytes of its number declares DMibReturnsPart())
void t55() { int x = 1; CFoo *ff(int &, CFoo *); CFoo L{}; g_k<CFoo *> = ff(x, &L); } // W the other argument
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// Declared to give a part of it back, the number is what the result can be (R221, R67).
void *fg_BytesOf(DMibReturnsPart() umint &_n);
char *fg_CharsOf(DMibReturnsPart() umint &_n);
void t90() { umint x = 1; g_k<void *> = fg_BytesOf(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'x' ends with its scope, {{.*}}
void t91() { umint x = 1; g_k<char *> = fg_CharsOf(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:{{[0-9]+}}: warning: 'x' ends with its scope, {{.*}}
