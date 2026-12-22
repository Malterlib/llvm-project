// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// R110: DMibStaticStorage on an ARRAY of pointers, a member or a parameter that is a reference to one: what each element
// points to has static storage. Verified at every store into it, at each aggregate initialization and at every call that
// gives the parameter; a pointer read from it is static storage. Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]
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
void c23() { CD const *N[] = {&gc_A, &gc_B}; fg_ReadArray(N); TCIndex<2> I(&gc_A, N); } // C lent, as one pointer is (2.1.7)
void w47() { CD const *N[] = {&gc_A, &gc_B}; fg_Read(N); TCIndex<2> I(&gc_A, N); } // W by its address: not lent, as one pointer isn't
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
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
// Lent by the one answer that a pointer has (R146): const at the parameter, not declared to cast it away or to keep it, no body
// here (KeptConstParameters is off), nothing given back that can refer to it.
void fg_Casts(DMibCastsAwayConst CD const *const (&_r)[2]);
void fg_Keeps(DMibKeepsArgument CD const *const (&_r)[2]);
void fg_KeepsDeclared(DMibKeepsArgument DMibStaticStorage CD const *const (&_r)[2]);
CD const **fg_PartOf(DMibReturnsPart() CD const *const *_p);
CD const *const (&fg_Same(DMibReturnsPart() CD const *const (&_r)[2]))[2];
CD const *const &fg_ElementOf(DMibReturnsPart() DMibStaticStorage CD const *const (&_r)[2]);
int fg_Count(CD const *const (&_r)[2]);
void fg_Seen(CD const *const (&_r)[2]) { (void)_r; }
struct CHolder { CHolder(DMibStaticStorage CD const *const (&_r)[2]); CD const *const *m_p; };
struct CReader { CReader(CD const *const (&_r)[2]); void f_Read(CD const *const (&_r)[2]) const; void f_Casts(DMibCastsAwayConst CD const *const (&_r)[2]); };
void c28() { CD const *N[] = {&gc_A, &gc_B}; (void)fg_Count(N); CReader R(N); R.f_Read(N); TCIndex<2> I(&gc_A, N); } // C
void w56() { CD const *N[] = {&gc_A, &gc_B}; fg_Casts(N); TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w57() { CD const *N[] = {&gc_A, &gc_B}; fg_Keeps(N); TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:79: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w58() { CD const *N[] = {&gc_A, &gc_B}; fg_KeepsDeclared(N); TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w59() { CD L; CD const *N[] = {&gc_A, &gc_B}; fg_PartOf(N)[0] = &L; TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w60() { CD L; CD const *N[] = {&gc_A, &gc_B}; const_cast<CD const *&>(fg_Same(N)[0]) = &L; TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w61() { CD L; CD const *N[] = {&gc_A, &gc_B}; const_cast<CD const *&>(fg_ElementOf(N)) = &L; TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w62() { CD const *N[] = {&gc_A, &gc_B}; fg_Seen(N); TCIndex<2> I(&gc_A, N); } // W a body is here
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w63(CReader &_R) { CD const *N[] = {&gc_A, &gc_B}; _R.f_Casts(N); TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w64(CD const *_p) { CD const *N[] = {_p, &gc_B}; N[0] = &gc_A; fg_Casts(N); TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:102: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w65(bool _b) { CD const *N[] = {&gc_A, &gc_B}; CD const *M[] = {&gc_A, &gc_B}; fg_Casts(_b ? N : M); TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:127: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
// Constants by the way to them (R146 (c)).
static constexpr char const *gc_Rows[][2] = {{"a", "b"}, {"c", "d"}};
struct CNamed { char const *m_Names[2]; int m_i; mutable char const *m_Changing[2]; };
static constexpr CNamed gc_Object = {{"a", "b"}, 1, {"a", "b"}};
static CNamed const gc_Mixed[] = {{{"a", "b"}, 1, {}}, {{"c", nullptr}, 2, {}}};
static CNamed g_Changes = {{"a", "b"}, 1, {}};
static CD const *const gc_Wrong[][2] = {{&gc_A, &gc_B}, {&gc_A, nullptr}};
__attribute__((weak)) extern char const *const g_Weak[2] = {"a", "b"};
void c29(bool _b) { static constexpr char const *c_N[] = {"c", "d"}; fg_TakeS(_b ? c_N : gc_Names); } // C
void c30(int _i) { fg_TakeS(gc_Rows[1]); fg_TakeS(gc_Rows[_i]); for (auto const &Row : gc_Rows) fg_TakeS(Row); } // C
void c31() { for (auto const &Row : gc_Rows) for (auto p : Row) fg_NeedS(p); } // C
void c32(int _i) { fg_TakeS(gc_Object.m_Names); fg_NeedS(gc_Object.m_Names[_i]); fg_TakeS(gc_Mixed[_i].m_Names); } // C
void c33() { auto const *p = &gc_Names; fg_TakeS(*p); auto const &r = gc_Rows[0]; fg_TakeS(r); } // C
void c34() { static CD const *const s_p = &gc_A; fg_Need(s_p); static char const *const s_s = "a"; fg_NeedS(s_s); } // C one pointer alike
void c35(int _i) { TCIndex<2> I(&gc_A, gc_Wrong[_i]); } // C
void w66(bool _b) { static char const *s_N[] = {"c", "d"}; fg_TakeS(_b ? s_N : gc_Names); } // W one arm can change
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w67() { fg_TakeS(gc_Object.m_Changing); } // W mutable
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w68() { fg_TakeS(g_Changes.m_Names); } // W not const
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w69() { fg_TakeS(g_Weak); } // W another definition can take its place
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w70() { static CD const *const s_N[][2] = {{&gc_A, &gc_B}, {&t_D, nullptr}}; TCIndex<2> I(&gc_A, s_N[1]); } // W that row
// CHECK-MESSAGES: :[[@LINE-1]]:103: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w71() { static CD const *const s_p = &t_D; fg_Need(s_p); } // W thread-local data
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w72(CD const *_p) { static CD const *const s_p = _p; fg_Need(s_p); } // W set at run time
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w73(CNamed const &_o) { fg_TakeS(_o.m_Names); } // W not a constant
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w74() { CD const *N[] = {&gc_A, &gc_B}; CHolder H(N); TCIndex<2> I(&gc_A, N); } // W the object can hold where the elements are
// CHECK-MESSAGES: :[[@LINE-1]]:80: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
struct CNamedIndex { CNamedIndex(char const *_pName, DMibStaticStorage CD const *const (&_r)[2]); char const *m_pName; };
struct CView { CView(DMibKeepsArgument DMibStaticStorage CD const *const (&_r)[2]); CD const *&operator [] (int); CD const *const *m_p; };
void c36(char const *_p) { CD const *N[] = {&gc_A, &gc_B}; CNamedIndex I(_p, N); } // C what the object holds can matter only later
void c37() { CD const *N[] = {&gc_A, &gc_B}; TCIndex<2> I(&gc_A, N); fg_Out(N); } // C taken after the call
void c38() { while (fg_Next()) { CD const *N[] = {&gc_A, &gc_B}; TCIndex<2> I(&gc_A, N); } } // C
void w75() { CD const *N[] = {&gc_A, &gc_B}; while (fg_Next()) { TCIndex<2> I(&gc_A, N); fg_Out(N); } } // W before the second round
// CHECK-MESSAGES: :[[@LINE-1]]:86: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w76() { CD L; CD const *N[] = {&gc_A, &gc_B}; CView V(N); V[0] = &L; TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:95: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w77(bool _b) { CD const *N[] = {&gc_A, &gc_B}; if (_b) fg_Out(N); TCIndex<2> I(&gc_A, N); } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
void w78() { CD const *N[] = {&gc_A, &gc_B}; auto f = [&] { N[0] = nullptr; }; fg_Next(); TCFunction<void ()> g = f; TCIndex<2> I(&gc_A, N); } // W kept by a closure
// CHECK-MESSAGES: :[[@LINE-1]]:138: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
CD const *const *fg_Undeclared(CD const *const (&_r)[2]);
void c39() { CD const *N[] = {&gc_A, &gc_B}; fg_Undeclared(N); (void)fg_Undeclared(N); TCIndex<2> I(&gc_A, N); } // C what it gives isn't used
void w79() { CD const *N[] = {&gc_A, &gc_B}; auto p = fg_Undeclared(N); const_cast<CD const **>(p)[0] = nullptr; TCIndex<2> I(&gc_A, N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:134: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
struct CLinked { CD const *m_pNext; CD const *m_Next[1]; };
static constexpr CLinked gc_Linked = {&gc_A, {&gc_A}};
void w80() { fg_Need(gc_Linked.m_pNext); } // W a member not declared so (6.1.3)
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void c40() { fg_Need(gc_Linked.m_Next[0]); } // C an element of a constant array
// An array member of a constant object by a reference, a base, a conditional, a binding, a pointer (R146 (c)): what is asked is
// the constant's value at the end of the way.
struct CRow { CD const *m_a[2]; int m_i; mutable CD const *m_Changing[2]; CD const *m_pOne; };
struct CTop { int m_n; CRow m_Row; };
struct CBaseRow { CD const *m_InBase[2]; };
struct CDerivedRow : CTop, CBaseRow { int m_k; };
inline constexpr CRow gc_Table[2] = {{{&gc_A, &gc_B}, 1, {}, nullptr}, {{&gc_B}, 2, {}, nullptr}};
inline constexpr CTop gc_Top = {1, {{&gc_A, &gc_B}, 1, {}, nullptr}};
inline constexpr CDerivedRow gc_Derived = {{1, {{&gc_A}, 1, {}, nullptr}}, {{&gc_B, &gc_A}}, 3};
static CRow const gc_WrongTable[2] = {{{&gc_A, &gc_B}, 1, {}, nullptr}, {{&t_D}, 2, {}, nullptr}};
static CDerivedRow const gc_WrongDerived = {{1, {{&gc_A}, 1, {}, nullptr}}, {{&t_D, &gc_A}}, 3};
void fg_Take(DMibStaticStorage CD const *const (&_a)[2]);
void c41() { for (auto &t : gc_Table) fg_Take(t.m_a); for (auto const &t : gc_Table) { fg_Need(t.m_a[1]); for (auto p : t.m_a) fg_Need(p); } } // C
void c42(int _i) { auto &t = gc_Table[_i]; fg_Take(t.m_a); auto &u = gc_Top.m_Row; fg_Take(u.m_a); fg_Take(gc_Top.m_Row.m_a); } // C
void c43(bool _b, int _i) { fg_Take((_b ? gc_Top.m_Row : gc_Table[_i]).m_a); } // C
void c44() { auto &[a, i, c, o] = gc_Table[0]; fg_Take(a); [&] { fg_Take(gc_Table[1].m_a); }(); } // C
void c45() { fg_Take(gc_Derived.m_InBase); fg_Take(gc_Derived.m_Row.m_a); CBaseRow const &b = gc_Derived; fg_Take(b.m_InBase); } // C
void c46() { auto const *p = &gc_Table[0]; fg_Take(p->m_a); ++p; fg_Take(p->m_a); } // C
void c48() { auto const *q = &gc_Derived; fg_Take(q->m_InBase); } // C
void c47() { while (fg_Next()) { CD const *N[] = {&gc_A, &gc_B}; TCIndex<2> I(&gc_A, N); fg_Out(N); } } // C made anew each round
void w81() { for (auto &t : gc_WrongTable) fg_Take(t.m_a); } // W the second row
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w82() { auto &t = gc_WrongTable[1]; fg_Take(t.m_a); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w92() { auto &t = gc_WrongTable[0]; fg_Take(t.m_a); } // W the address of thread-local data is no constant: nothing of the table is one
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w83() { auto const *p = &gc_WrongTable[0]; fg_Take(p[1].m_a); } // W a pointer can be stepped
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w84() { auto const *p = &gc_WrongTable[0]; ++p; fg_Take(p->m_a); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w85() { fg_Take(gc_WrongDerived.m_InBase); CBaseRow const &b = gc_WrongDerived; fg_Take(b.m_InBase); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:94: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w86() { for (auto &t : gc_Table) fg_Take(t.m_Changing); } // W mutable
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w87() { for (auto &t : gc_Table) fg_Need(t.m_pOne); } // W a member not declared so (6.1.3)
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w88(CRow const &_r) { auto &t = fg_Next() ? gc_Table[0] : _r; fg_Take(t.m_a); } // W one arm isn't constant
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w89() { static CD const *const s_N[] = {&gc_A, &t_D}; auto q = s_N; fg_Need(q[1]); } // W by a pointer to the first
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w90() { static CD const *const s_N[] = {&gc_A, &t_D}; for (auto p : s_N) fg_Need(p); } // W the second element
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
void w91() { while (fg_Next()) { CD const *N[] = {&gc_A, &gc_B}; fg_Out(N); TCIndex<2> I(&gc_A, N); } } // W in the same round
// CHECK-MESSAGES: :[[@LINE-1]]:97: warning: '_Names' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
