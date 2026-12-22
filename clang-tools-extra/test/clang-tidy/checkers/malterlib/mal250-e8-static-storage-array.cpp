// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// R110: DMibStaticStorage on an ARRAY of pointers, a member or a parameter that is a reference to one: what each element
// points to has static storage. Verified at every store into it, at each aggregate initialization and at every call that
// gives the parameter; a pointer read from it is static storage. Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
inline constexpr CD gc_A;
inline constexpr CD gc_B;
void fg_Need(DMibStaticStorage CD const *_p);
void fg_NeedRef(DMibStaticStorage CD const &_r);
void fg_Out(CD const *(&_r)[2]);
void fg_OutPointer(CD const **_p);
void fg_Read(CD const *const *_p);
bool fg_Next();
void fg_Look(CD const *_p);
template <int t_n>
struct TCIndex
{
	constexpr TCIndex(DMibStaticStorage CD const *_pName, DMibStaticStorage CD const *const (&_Names)[t_n]) : m_pName(_pName)
	{
		for (int i = 0; i < t_n; ++i)
			m_Names[i] = _Names[i]; // C
	}
	constexpr TCIndex(CD const *const (&_Names)[t_n])
	{
		for (int i = 0; i < t_n; ++i)
			m_Names[i] = _Names[i]; // W the parameter isn't declared so
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
	}
	void f_Visit() const { fg_Need(m_Names[0]); fg_NeedRef(*m_Names[1]); fg_Need(m_pName); } // C
	DMibStaticStorage CD const *m_pName = nullptr;
	DMibStaticStorage CD const *m_Names[t_n] = {};
};
void c01() { TCIndex<2> I(&gc_A, {&gc_A, &gc_B}); I.f_Visit(); } // C
void c02() { CD const *Names[] = {&gc_A, &gc_B}; TCIndex<2> I(&gc_A, Names); } // C a local array of static addresses
void w01() { CD L; TCIndex<2> I(&gc_A, {&gc_A, &L}); } // W a local given at run time
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w02(CD const *_p) { CD const *Names[] = {&gc_A, _p}; TCIndex<2> I(&gc_A, Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w03(CD const *_p) { CD const *Names[] = {&gc_A, &gc_B}; Names[1] = _p; TCIndex<2> I(&gc_A, Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w04() { CD const *Names[] = {&gc_A, &gc_B}; fg_Out(Names); TCIndex<2> I(&gc_A, Names); } // W changed elsewhere
// CHECK-MESSAGES: :[[@LINE-1]]:85: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w05(int _i, CD const *_p) { CD const *Names[] = {&gc_A, &gc_B}; Names[_i] = _p; TCIndex<2> I(&gc_A, Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:106: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w06() { CD const *Names[] = {&gc_A, &gc_B}; fg_OutPointer(&Names[1]); TCIndex<2> I(&gc_A, Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:96: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w07(CD const *const (&_Names)[2]) { TCIndex<2> I(&gc_A, _Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w23(CD const *const (&_Names)[2]) { TCIndex<2> I(_Names); } // C the constructor's body reports it
void w08() { CD const *Names[2]; TCIndex<2> I(&gc_A, Names); } // W no values
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
struct CAggregate
{
	DMibStaticStorage CD const *m_Names[2] = {};
	DMibStaticStorage CD const *m_Grid[2][2] = {};
};
void c03() { CAggregate A{.m_Names = {&gc_A, &gc_B}}; fg_Need(A.m_Names[1]); (void)A; } // C
void c04() { CAggregate A{{&gc_A}}; A.m_Names[1] = &gc_B; A.m_Grid[0][1] = A.m_Names[0]; fg_Need(A.m_Grid[1][1]); } // C
void w09() { CD L; CAggregate A{.m_Names = {&gc_A, &L}}; (void)A; } // W one static, one local
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w10() { CD L; CAggregate A; A.m_Names[1] = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w11(int _i) { CD L; CAggregate A; A.m_Names[_i] = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w12() { CD L; CAggregate A; A.m_Grid[1][0] = &L; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'm_Grid' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w13() { CAggregate A; fg_Out(A.m_Names); } // W given where it can be changed
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w14() { CAggregate A; fg_OutPointer(A.m_Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w15() { CAggregate A; fg_OutPointer(&A.m_Names[1]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void c05() { CAggregate A; fg_Read(A.m_Names); } // C given as const pointers
void c06(CAggregate const &_A, int _i) { for (auto *p : _A.m_Names) fg_Need(p); fg_Need(_A.m_Names[_i]); } // C
void c07(CAggregate const &_A) { TCIndex<2> I(&gc_A, _A.m_Names); } // C an array declared so
void w16(CAggregate &_A, CD const *_p) { for (auto *&p : _A.m_Names) p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w17(CAggregate &_A, CD const *_p) { _A.m_Names[0] = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void c10(CAggregate &_A) { ++_A.m_Names[0]; } // C stepped by a number, as a plain declared pointer
void c08(CAggregate &_A, CAggregate const &_B) { _A = _B; } // C copied
struct CSingle { DMibStaticStorage CD const *m_p = nullptr; };
void c09(CSingle &_o) { _o.m_p = &gc_A; } // C
void w19(CSingle &_o, CD const *_p) { _o.m_p = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
struct CMisuse { DMibStaticStorage CD m_Objects[2]; union { DMibStaticStorage CD const *m_u[2]; int m_i; }; }; // W misuses
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'm_Objects' is declared to point to what has static storage duration (DMibStaticStora{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:89: warning: 'm_u' is declared to point to what has static storage duration (DMibStaticStorage), b{{.*}}
struct CNoValue { DMibStaticStorage CD const *m_Names[2]; }; // W no value
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w20(CAggregate &_A) { CD const **p = _A.m_Names; (void)p; } // W a pointer to a slot that isn't to const
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void c11(CAggregate const &_A) { CD const *const *p = _A.m_Names; fg_Need(p[1]); ++p; fg_Need(*p); } // C
void w21(CAggregate const &_A, CD const *const *_p) { CD const *const *p = _A.m_Names; if (fg_Next()) p = _p; fg_Need(*p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w22() { auto p = &CAggregate::m_Names; (void)p; } // W a pointer to the member
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: a pointer to 'm_Names', a member declared to point to what has static storage duratio{{.*}}
struct CBase { virtual void f_Take(DMibStaticStorage CD const *const (&_a)[2]); };
struct CDerived : CBase { void f_Take(CD const *const (&_a)[2]) override; }; // W declared otherwise than what it overrides
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_a' of 'f_Take' isn't declared to point to what has static storage duration (DMibSta{{.*}}
void c12(CAggregate &_A) { for (auto *p : _A.m_Names) fg_Need(p); for (auto *const &p : _A.m_Names) fg_Need(p); } // C
void c13(CAggregate const &_A) { CAggregate B(_A); CAggregate C(static_cast<CAggregate &&>(B)); B = C; fg_Need(B.m_Names[0]); } // C
void w24(CAggregate &_A, CD const *_p) { *_A.m_Names = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w25(CAggregate &_A, CD const *_p) { __builtin_memcpy(_A.m_Names, &_p, sizeof _p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void c14(CAggregate const &_A) { fg_Look(_A.m_Names[0]); CD const *p = *_A.m_Names; fg_Need(p); (void)sizeof(_A.m_Names); } // C
template <typename T> void fg_SwapThem(T &_a, T &_b);
struct CNested { CAggregate m_A; int m_i = 0; };
struct CInit { CInit(CD const *_p) : m_Names{&gc_A, _p} {} DMibStaticStorage CD const *m_Names[2] = {}; }; // W in the initializer list
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
struct CInitGood { CInitGood(DMibStaticStorage CD const *_p) : m_Names{&gc_A, _p} {} DMibStaticStorage CD const *m_Names[2] = {}; }; // C
void w26(CAggregate &_A, CD const *_p) { CD const *&r = _A.m_Names[0]; r = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:76: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w27(CAggregate &_A, CD const *_p) { auto &[a, b] = _A.m_Names; a = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w28(CAggregate &_A, CD const *_p) { fg_SwapThem(_A.m_Names[0], _p); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w29(CD const *_p) { CNested N{.m_A = {.m_Names = {nullptr, _p}}}; (void)N; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w30(CD const *_p) { CAggregate *pA = new CAggregate{{_p}}; (void)pA; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w31(CAggregate &_A, CD const *_p) { [&] { _A.m_Names[1] = _p; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w32(CAggregate &_A) { TCFunction<void ()> f = [&a = _A.m_Names] { (void)a; }; } // W a view that can change it leaves
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w33(CAggregate &_A) { fg_Out(const_cast<CD const *(&)[2]>(static_cast<CAggregate const &>(_A).m_Names)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
CD const *(&w34(CAggregate &_A))[2] { return _A.m_Names; } // W returned where it can be changed
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w35(bool _b, CAggregate &_A, CD const *_p) { (_b ? _A.m_Names[0] : _A.m_Names[1]) = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:90: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
void w36(CAggregate *_pA, CD const *_p) { _pA->m_Grid[1][1] = _p; auto *pRow = _pA->m_Grid[0]; pRow[0] = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_Grid' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:80: warning: 'm_Grid' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w37(DMibStaticStorage CD const *(&_Names)[2], CD const *_p) { _Names[0] = _p; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w38() { CD const *Names[] = {&gc_A, &gc_B}; void(*f)(CD const *(&)[2]) = &fg_Out; f(Names); TCIndex<2> I(&gc_A, Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:118: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w39(CD const *_p) { CD const *Names[] = {&gc_A, &gc_B}; [&] { Names[0] = _p; }(); TCIndex<2> I(&gc_A, Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w40(CD const *_p) { CD const *Names[] = {&gc_A, &gc_B}; auto &r = Names; r[0] = _p; TCIndex<2> I(&gc_A, Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w41(CD const *_p) { CD const *Names[] = {&gc_A, &gc_B}; for (auto *&p : Names) p = _p; TCIndex<2> I(&gc_A, Names); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:113: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void c15(CAggregate const &_A) { auto &[a, b] = _A.m_Names; fg_Need(a); CNested N{.m_A = {.m_Names = {nullptr, &gc_B}}}; fg_Need(N.m_A.m_Names[1]); } // C
void c16(CAggregate const *_pA) { fg_Need(_pA->m_Grid[1][0]); [&] { fg_Need(_pA->m_Names[1]); }(); } // C
void c17(bool _b, CAggregate const &_A, CAggregate const &_B) { fg_Need((_b ? _A : _B).m_Names[0]); fg_Need(_b ? _A.m_Names[0] : _B.m_Names[1]); } // C
// A constant array of static storage is proven by its initializer, element by element, as one constant pointer is (R133).
void fg_TakeS(DMibStaticStorage char const *const (&_a)[2]);
void fg_NeedS(DMibStaticStorage char const *_p);
void fg_ReadArray(CD const *const (&_r)[2]);
void fg_TakeChanging(DMibStaticStorage CD const *(&_r)[2]);
static constexpr char const *gc_Names[] = {"a", "b"};
char const *const gc_Null[2] = {"a"};
extern char const *const g_Declared[2];
thread_local CD t_D;
struct CLists { static constexpr char const *mc_Names[] = {"a", "b"}; static char const *const ms_Declared[2]; };
void c18() { static constexpr char const *c_N[] = {"a", "b"}; fg_TakeS(c_N); fg_TakeS(gc_Names); fg_TakeS(CLists::mc_Names); } // C
void c19() { static char const *const c_N[] = {__func__, "b"}; fg_TakeS(c_N); fg_TakeS(gc_Null); } // C
void c20(int _i) { fg_NeedS(gc_Names[1]); fg_NeedS(gc_Names[_i]); for (auto p : gc_Names) fg_NeedS(p); } // C elements of one
void c21() { char const *N[] = {gc_Names[0], gc_Names[1]}; fg_TakeS(N); } // C copied into a local array
void c22() { static CD const *const s_N[] = {&gc_A, nullptr}; TCIndex<2> I(&gc_A, s_N); } // C
void w42() { static char const *s_N[] = {"a", "b"}; fg_TakeS(s_N); } // W it can be changed
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w43() { fg_TakeS(g_Declared); } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w44() { fg_TakeS(CLists::ms_Declared); } // W only declared
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w45(char const *_p) { static char const *const s_N[] = {"a", _p}; fg_TakeS(s_N); } // W set at run time
// CHECK-MESSAGES: :[[@LINE-1]]:81: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w46() { static CD const *const s_N[] = {&gc_A, &t_D}; TCIndex<2> I(&gc_A, s_N); } // W thread-local data
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void c27() { constexpr char const *c_N[] = {"a", "b"}; fg_TakeS(c_N); } // C a local one
void w48() { static char const *const volatile s_N[] = {"a", "b"}; fg_NeedS(s_N[0]); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:77: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
// A local array: read by another function before, given to a declared parameter that puts only what is static in it, and the
// stores that reach the call (2.1.2).
void c23() { CD const *N[] = {&gc_A, &gc_B}; fg_ReadArray(N); fg_Read(N); TCIndex<2> I(&gc_A, N); } // C
void c24() { CD const *N[] = {&gc_A, &gc_B}; fg_TakeChanging(N); TCIndex<2> I(&gc_A, N); } // C
void c25(CD const *_p) { CD const *N[] = {_p, &gc_B}; N[0] = &gc_A; TCIndex<2> I(&gc_A, N); } // C overwritten before the call
void c26(CD const *_p) { CD const *N[] = {&gc_A, &gc_B}; TCIndex<2> I(&gc_A, N); N[1] = _p; } // C stored after it
void w49(CD const *_p) { CD const *N[] = {_p, &gc_B}; if (fg_Next()) N[0] = &gc_A; TCIndex<2> I(&gc_A, N); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:104: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w50(CD const *_p, int _i) { CD const *N[] = {_p, &gc_B}; N[_i] = &gc_A; TCIndex<2> I(&gc_A, N); } // W which one isn't told
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w51(CD const *_p) { CD const *N[] = {&gc_A, &gc_B}; while (fg_Next()) { TCIndex<2> I(&gc_A, N); N[1] = _p; } } // W the second round
// CHECK-MESSAGES: :[[@LINE-1]]:98: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w52(CD const *_p, int _i) { CD const *N[] = {&gc_A, &gc_B}; N[_i] = _p; N[0] = &gc_A; TCIndex<2> I(&gc_A, N); } // W the other element
// CHECK-MESSAGES: :[[@LINE-1]]:112: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w53(CD const *_p) { CD const *N[] = {&gc_A, &gc_B}; const_cast<CD const **>(static_cast<CD const *const *>(N))[0] = _p; TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w54(CD const *_p) { CD const *N[] = {&gc_A, &gc_B}; CD const *const *q = N; const_cast<CD const *&>(q[1]) = _p; TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w55(CD const *_p) { CD const *N[2][2] = {{&gc_A, &gc_B}, {_p}}; CAggregate A; A.m_Grid[0][0] = N[1][0]; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_Grid' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
