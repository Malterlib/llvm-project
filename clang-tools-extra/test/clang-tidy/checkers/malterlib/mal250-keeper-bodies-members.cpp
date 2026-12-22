// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// However the member is bound that keeps what a declared parameter is given, its class's bodies are asked (R126). W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-runs-in-place.h"
#include "malterlib-not-given-back.h"
#include "malterlib-concurrency.h"
struct CD { int m_V = 0; ~CD(); }; struct CFo { CFo(); template <typename F> CFo(DMibKeepsArgument F &&_f) : m_p(new auto(_f)) {} CFo(CFo const &); CFo(CFo &&); CFo(CFo &); CFo &operator = (CFo const &); ~CFo(); void operator () () const; void *m_p; };
struct CV { CFo m_f; int m_n = 0; bool operator == (CV const &_o) const; CV(); CV(DMibKeepsArgument CFo &&_f); CV(CV const &); CV &operator = (CV const &); ~CV(); void f_Insert(DMibKeepsArgument CFo &&_f); void f_Run(); CFo &f_Get(); CFo *f_Ptr(); template <typename F> void f_ForEach(F &&_f) { _f(m_f); } };
extern bool g_b; inline CV g_V; inline CV *g_pV; inline CFo g_f; inline int g_n; struct CP { CFo m_f; int m_n = 0; }; struct CP2 { CP m_P; int m_k = 0; }; inline CP g_P; inline CP2 g_P2; void fg_Take(CV &&); void fg_Swap2(CV &, CV &);
void fg_UndC(CV const &_v); void fg_Und(CV &_v); int fg_NGB(DMibNotGivenBack CV const &_v); int fg_NGBm(DMibNotGivenBack CV &_v); template <typename T> struct TCRefW { T *m_p; TCRefW(T *_p) : m_p(_p) {} T &operator * () const { return *m_p; } T *operator -> () const { return m_p; } }; struct CPl { CV *m_p = nullptr; };
#define KA DMibKeepsArgument
#define USE(K) void K##_u() { CD L; CV C; K g(C); INS; }
#define USES(K) void K##_u() { CD L; CV C; K g; g.f_Set(C); INS; }
#define F [&] { (void)L; }
#define INS C.f_Insert(F)
struct A01 { CV &m_r; A01(KA CV &_r) : m_r(_r) {} ~A01() { g_V = m_r; } }; USE(A01) // W the ruling
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_r' can refer to what 'A01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A02 { CV const &m_r; A02(KA CV const &_r) : m_r(_r) {} ~A02() { g_V = m_r; } }; USE(A02) // W to const
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_r' can refer to what 'A02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A03 { CV *m_p; A03(KA CV &_r) { m_p = &_r; } ~A03() { g_V = *m_p; } }; USE(A03) // W bound in the body
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_p' can refer to what 'A03' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:79: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A04 { CV &m_r; A04(KA CV &_r) : A04(_r, 1) {} A04(CV &_r, int) : m_r(_r) {} ~A04() { g_V = m_r; } }; USE(A04) // W delegates to an undeclared one
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'm_r' can refer to what 'A04' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:109: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A05 { CV &m_r; A05(KA CV &_r) : A05(_r, 1) {} A05(KA CV &_r, int) : m_r(_r) {} ~A05() { g_V = m_r; } }; USE(A05) // W delegates to a declared one
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: 'm_r' can refer to what 'A05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:112: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A06 { CV *m_p = nullptr; void f_Set(KA CV &_r) { m_p = &_r; } ~A06() { g_V = *m_p; } }; USES(A06) // W by a setter
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: 'm_p' can refer to what 'A06' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:96: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A07 { CV *m_p; A07(KA CV &_r) { CV *p = &_r; m_p = p; } ~A07() { g_V = *m_p; } }; USE(A07) // W bound through a local pointer
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_p' can refer to what 'A07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A08 { CV *m_p; A08(KA CV &_r) { CV &r = _r; m_p = &r; } ~A08() { g_V = *m_p; } }; USE(A08) // W bound through a local reference
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'm_p' can refer to what 'A08' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A09 { CV *m_p; A09(KA CV &_r) : m_p(g_b ? &_r : nullptr) {} ~A09() { if (m_p) g_V = *m_p; } }; USE(A09) // W bound on one arm
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'm_p' can refer to what 'A09' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:103: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A10 { CPl m_i; A10(KA CV &_r) { m_i.m_p = &_r; } ~A10() { g_V = *m_i.m_p; } }; USE(A10) // W in a member struct
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_i' can refer to what 'A10' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:87: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A11 { CPl m_i; A11(KA CV &_r) : m_i{&_r} {} ~A11() { g_V = *m_i.m_p; } }; USE(A11) // W in a member struct, braces
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_i' can refer to what 'A11' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:82: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A12 { TCRefW<CV> m_w; A12(KA CV &_r) : m_w(&_r) {} ~A12() { g_V = *m_w; } }; USE(A12) // W in a pointer wrapper
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_w' can refer to what 'A12' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:85: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A13 { CV *m_a[2]; A13(KA CV &_r) { m_a[0] = &_r; } ~A13() { g_V = *m_a[0]; } }; USE(A13) // W in an array
// CHECK-MESSAGES: :[[@LINE-1]]:74: warning: 'm_a' can refer to what 'A13' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:88: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A14 { CV &m_r; A14(KA CV &_r) : m_r(_r) {} static void fs_Out(A14 &_k) { g_V = _k.m_r; } ~A14() { fs_Out(*this); } }; USE(A14) // W a static member given *this
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'm_r' can refer to what 'A14' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:126: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A15 { CV &m_r; A15(KA CV &_r) : m_r(_r) {} friend void fg_OutA(A15 &_k) { g_V = _k.m_r; } ~A15() { fg_OutA(*this); } }; USE(A15) // W known false until 7.2.1g: limit of the first push (R126): a friend given *this
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A16 { CV &m_r; A16(KA CV &_r) : m_r(_r) {} ~A16() { auto l = [&] { g_V = m_r; }; l(); } }; USE(A16) // W a closure in the destructor
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: 'm_r' can refer to what 'A16' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:99: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A17 { CV &m_r; A17(KA CV &_r) : m_r(_r) {} ~A17() { [this] { g_V = m_r; }(); } }; USE(A17) // W a closure with this
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'm_r' can refer to what 'A17' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:90: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A18 { CV &m_r; A18(KA CV &_r) : m_r(_r) {} void f_Out() { g_V = m_r; } ~A18() { f_Out(); } }; USE(A18) // W a method the destructor calls
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_r' can refer to what 'A18' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:102: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A19 { CV &m_r; A19(KA CV &_r) : m_r(_r) {} ~A19() { CV D = m_r; g_V = D; } }; USE(A19) // W through a local copy
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'm_r' can refer to what 'A19' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:86: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A20 { CV &m_r; A20(KA CV &_r) : m_r(_r) {} ~A20() { fg_UndC(m_r); } }; USE(A20) // W known false until 7.2.1g: second line: given on (R126)
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A21 { CV &m_r; A21(KA CV &_r) : m_r(_r) {} ~A21() { g_pV = &m_r; } }; USE(A21) // W its address
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'm_r' can refer to what 'A21' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A22 { CV &m_r; A22(KA CV &_r) : m_r(_r) {} ~A22() { g_f = m_r.m_f; } }; USE(A22) // W a part
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'm_r' can refer to what 'A22' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:80: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A23 { CV &m_r; A23(KA CV &_r) : m_r(_r) {} ~A23() { m_r.f_ForEach([](CFo &f) { g_f = f; }); } }; USE(A23) // W a visitor
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'm_r' can refer to what 'A23' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:105: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A24 { CFo &m_r; A24(KA CV &_r) : m_r(_r.m_f) {} ~A24() { g_f = m_r; } }; USE(A24) // W bound to a part of it
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_r' can refer to what 'A24' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A25 { CV &m_r; A25(KA CV &_r) : m_r(_r) { g_V = m_r; } }; USE(A25) // W in the constructor itself
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_r' can refer to what 'A25' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:66: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A26 { CFo m_c; CV &m_r; A26(KA CV &_r) : m_c(_r.m_f), m_r(_r) {} ~A26() { g_f = m_c; } }; USE(A26) // W a copy of a part in a member, copied out
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'm_c' can refer to what 'A26' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:98: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A27 { CV m_c; A27(KA CV const &_r) : m_c(_r) {} ~A27() { g_V = m_c; } }; USE(A27) // W a copy in a member, copied out
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'm_c' can refer to what 'A27' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:81: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A28 { CV *m_p; CV m_o; A28(KA CV &_r) : m_p(&_r) {} void f_Re() { m_p = &m_o; } ~A28() { g_V = *m_p; } }; USE(A28) // W may be pointed elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: 'm_p' can refer to what 'A28' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:114: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A29 { CV &m_r; A29(KA CV &_r) : m_r(_r) {} void f_Copy(A29 &_o) { g_V = _o.m_r; } ~A29() { f_Copy(*this); } }; USE(A29) // W another object of its class
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'm_r' can refer to what 'A29' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:119: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct A30 { CV &m_r; A30(KA CV &_r) : m_r(_r) {} ~A30(); };  inline A30::~A30() { g_V = m_r; } struct A30x { }; USE(A30) // W out of line
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_r' can refer to what 'A30' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:114: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct B01b { CV &m_r; B01b(CV &_r) : m_r(_r) {} }; struct B01 : B01b { B01(KA CV &_r) : B01b(_r) {} ~B01() { g_V = m_r; } }; USE(B01) // W an undeclared base binds it
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'm_r' can refer to what 'B01' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:127: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct B02b { CV &m_r; B02b(KA CV &_r) : m_r(_r) {} }; struct B02 : B02b { B02(KA CV &_r) : B02b(_r) {} ~B02() { g_V = m_r; } }; USE(B02) // W a declared base binds it
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'm_r' can refer to what 'B02' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:130: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
template <typename T> struct TB03 { T &m_r; TB03(KA T &_r) : m_r(_r) {} ~TB03() { g_V = m_r; } }; using B03 = TB03<CV>; USE(B03) // W a template
// CHECK-MESSAGES: :[[@LINE-1]]:89: warning: 'm_r' can refer to what 'TB03<CV>' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:121: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct B04 { CV *m_p; ~B04() { g_V = *m_p; } }; void B04_u() { CD L; CV C; B04 g{&C}; INS; } // W an aggregate: no constructor
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it){{.*}}
struct B05 { CV &m_r; B05(KA CV &_r); ~B05() { g_V = m_r; } }; USE(B05) // W the binding isn't seen, the use is
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_r' can refer to what 'B05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:64: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct B06 { CV &m_r; B06(KA CV &_r) : m_r(_r) {} ~B06(); }; USE(B06) // W known false until 7.2.1g: the destructor isn't seen: trusted
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct B07 { CV &m_r; B07(KA CV &_r) : m_r(_r) {} void f_Out() { g_V = m_r; } }; struct B07d : B07 { B07d(KA CV &_r) : B07(_r) {} ~B07d() { f_Out(); } }; USE(B07d) // W a base's method
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: 'm_r' can refer to what 'B07' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:155: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct CNum { int m_n; CNum *m_pN; }; inline CNum *g_pNum; inline CNum g_Num; inline int *g_pI; inline char const *g_pC;
struct N01 { int &m_r; N01(KA int &_r) : m_r(_r) {} ~N01() { g_n = m_r; } }; void N01_u() { int L = 0; N01 g(L); } // C a number copied
struct N02 { int &m_r; N02(KA int &_r) : m_r(_r) {} ~N02() { g_pI = &m_r; } }; void N02_u() { int L = 0; N02 g(L); } // C? limit of the first push (R126): the address of a number
struct CPod { int m_n; }; inline CPod g_Pod; inline CPod *g_pPod; struct N03 { CPod &m_r; N03(KA CPod &_r) : m_r(_r) {} ~N03() { g_Pod = m_r; } }; void N03_u() { CPod L; N03 g(L); } // C a plain struct copied
struct N04 { CPod &m_r; N04(KA CPod &_r) : m_r(_r) {} ~N04() { g_pPod = &m_r; } }; void N04_u() { CPod L; N04 g(L); } // C? limit of the first push (R126): the address of a plain struct
struct N05 { CNum &m_r; N05(KA CNum &_r) : m_r(_r) {} ~N05() { g_pNum = &m_r; } }; void N05_u() { CNum L; N05 g(L); } // W its address, a class with a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_r' can refer to what 'N05' is given to keep only as long as the object lives (DMibKeepsArgument), but here it, a part {{.*}}
struct N06 { CPod *m_p; N06(KA CPod *_p) : m_p(_p) {} ~N06() { g_pPod = m_p; } }; void N06_u() { CPod L; N06 g(&L); } // C? limit of the first push (R126): a pointer to a plain struct
struct N07 { char const *m_p; N07(KA char const *_p) : m_p(_p) {} ~N07() { g_pC = m_p; } }; void N07_u() { char L[4] = {}; N07 g(L); } // C? limit of the first push (R126): characters
struct C01 { CV &m_r; C01(KA CV &_r) : m_r(_r) {} ~C01() { m_r.f_Run(); } }; USE(C01) // W known false until 7.2.1g: runs it
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C02 { CV &m_r; C02(KA CV &_r) : m_r(_r) {} ~C02() { g_n = m_r.m_n; } }; USE(C02) // W known false until 7.2.1g: reads a number
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C03 { CV &m_r; C03(KA CV &_r) : m_r(_r) {} bool f_Is(CV const &_o) const { return m_r == _o; } }; USE(C03) // W known false until 7.2.1g: compares
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C04 { CV &m_r; C04(KA CV &_r) : m_r(_r) {} ~C04() { g_n = fg_NGB(m_r) + fg_NGBm(m_r); } }; USE(C04) // W known false until 7.2.1g: declared harmless
// CHECK-MESSAGES: :[[@LINE-1]]:99: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C05 { CV &m_r; C05(KA CV &_r) : m_r(_r) {} ~C05() { CV D = m_r; D.f_Run(); } }; USE(C05) // W known false until 7.2.1g: a local copy
// CHECK-MESSAGES: :[[@LINE-1]]:88: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C06 { CV &m_r; CV m_c; C06(KA CV &_r) : m_r(_r) {} void f_Keep() { m_c = m_r; } }; USE(C06) // W known false until 7.2.1g: copied into its own member
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C07 { CV &m_r; CV m_o; C07(KA CV &_r) : m_r(_r), m_o(_r) {} ~C07() { m_r = m_o; } }; USE(C07) // W known false until 7.2.1g: put back
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C08 { CV &m_r; C08(KA CV &_r) : m_r(_r) {} DMibReturnsPart() CV &f_Get() { return m_r; } }; USE(C08) // W known: a reference member is no part of the object
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'f_Get' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be; return o{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:100: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C09 { CV &m_r; C09(KA CV &_r) : m_r(_r) {} ~C09() { m_r = CV(); } }; USE(C09) // W known false until 7.2.1g: replaced
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C10 { CV *m_p; C10(KA CV &_r) : m_p(&_r) {} ~C10() { if (m_p) m_p->f_Run(); m_p = nullptr; } }; USE(C10) // W known false until 7.2.1g: tested, run, cleared
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C11 { CV &m_r; CV *m_p; C11(KA CV &_r) : m_r(_r) { m_p = &m_r; } ~C11() { m_p->f_Run(); } }; USE(C11) // W known false until 7.2.1g: its address in its own member
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C12 { CV &m_r; C12(KA CV &_r) : m_r(_r) {} ~C12() { m_r.f_ForEach([](CFo &f) { f(); }); } }; USE(C12) // W known false until 7.2.1g: each run
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C13 { CV &m_r; C13(KA CV &_r) : m_r(_r) {} ~C13() { m_r.f_Insert(CFo()); } }; USE(C13) // W known false until 7.2.1g: put something in
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
struct C14 { CV &m_r; C14(KA CV &_r) : m_r(_r) {} CV &f_Get() { return m_r; } }; USE(C14) // W known false until 7.2.1g: second line: returned (R126)
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
