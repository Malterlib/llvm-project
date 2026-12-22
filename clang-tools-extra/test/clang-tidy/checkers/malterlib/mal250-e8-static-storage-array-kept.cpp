// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const,malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// R110: what a pointer read from an array declared DMibStaticStorage points to never ends: kept, returned, given to a
// callable or held in a result, it is no lifetime question. The visitors of an index description hand out references to
// what the elements point to. Marks: // W wrong, // C correct.
#include "malterlib-actor-phase.h"
#define DMibCastsAwayConst [[clang::annotate("malterlib-casts-away-const")]]
#include "malterlib-runs-in-place.h"
using namespace NMib::NConcurrency;
struct CD { int m_V = 0; };
inline constexpr CD gc_A;
struct CList { void f_InsertLast(DMibKeepsArgument CD const *_p); CD const *m_p[4] = {}; };
struct CKeep { CD const *m_p = nullptr; DMibStaticStorage CD const *m_pStatic = nullptr; };
struct CDescription { CList m_Columns; CD const *m_pName = nullptr; };
template <int t_n>
struct TCIndex
{
	constexpr TCIndex(DMibStaticStorage CD const *const (&_Names)[t_n])
	{
		for (int i = 0; i < t_n; ++i)
			m_Names[i] = _Names[i]; // C
	}
	template <typename tf_F>
	constexpr decltype(auto) f_ForEach(DMibRunsGivenFunctionInPlace tf_F &&_f) const { return _f(*m_Names[0], *m_Names[1]); } // C
	CDescription f_Describe() const
	{
		CDescription D;
		f_ForEach([&](DMibStaticStorage auto const &...p_Names) { ([&] { D.m_Columns.f_InsertLast(&p_Names); }(), ...); }); // C
		D.m_pName = m_Names[0]; // C
		return D;
	}
	DMibStaticStorage CD const *m_Names[t_n] = {};
};
CDescription c01() { static constexpr TCIndex<2> s_I({&gc_A, &gc_A}); return s_I.f_Describe(); } // C
CDescription c02() { TCIndex<2> I({&gc_A, &gc_A}); return I.f_Describe(); } // C the index ends, the names don't
void c03(CKeep &_K, DMibStaticStorage CD const *const (&_Names)[2]) { _K.m_p = _Names[0]; _K.m_pStatic = _Names[1]; } // C
CD const *c04(TCIndex<2> const &_I) { return _I.m_Names[0]; } // C
DMibStaticStorage CD const *c05(DMibStaticStorage CD const *const (&_Names)[2]) { return _Names[1]; } // C
CD const *c06() { TCIndex<2> I({&gc_A, &gc_A}); return I.m_Names[0]; } // C
void w01(CKeep &_K, DMibStaticStorage CD const *const (&_Names)[2]) { CD L; _K.m_pStatic = &L; (void)_Names; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:92: warning: 'L' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:92: warning: 'm_pStatic' is declared to point to what has static storage duration (DMibStaticStora{{.*}}
CD const *const *w02() { TCIndex<2> I({&gc_A, &gc_A}); return I.m_Names; } // W the array itself ends
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'I' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
struct CPlain { CD const *m_Names[2] = {}; };
void w03(CKeep &_K, CD const *const (&_Names)[2]) { _K.m_pStatic = _Names[0]; } // W not declared
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'm_pStatic' is declared to point to what has static storage duration (DMibStaticStora{{.*}}
void w04(CList &_L, CD const &_r) { _L.f_InsertLast(&_r); } // W a parameter not declared so
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the ca{{.*}}
struct CPoint { CD const *const *m_pp = nullptr; };
void w05(CPoint &_P, DMibStaticStorage CD const *const (&_Names)[2]) { _P.m_pp = &_Names[1]; } // W the array is the caller's
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_Names' is given by reference to const, which callers trust not to be kept beyond th{{.*}}
void w06() { CPlain P; auto f = [](DMibStaticStorage auto const &_r) { (void)_r; }; f(*P.m_Names[0]); } // W given to a closure
// CHECK-MESSAGES: :[[@LINE-1]]:87: warning: '_r' is declared to refer to what has static storage duration (DMibStaticStorage), bu{{.*}}
void c07(CList &_L, DMibStaticStorage CD const &_r) { _L.f_InsertLast(&_r); } // C
// The factories of the real index: consteval, so what they leave behind points to static storage only (the language refuses
// anything else).
struct CStrConst { CD const &m_Str; };
struct CStrData { CD m_Str; };
struct CNames { DMibStaticStorage CD const *m_Names[2] = {}; };
template <typename ...tfp_C>
consteval auto fg_Index(tfp_C &&...p_Names) { CD const *Names[] = {&p_Names.m_Str...}; return TCIndex<sizeof...(tfp_C)>(Names); } // C
template <typename ...tfp_C>
consteval auto fg_Names(tfp_C &&...p_Names) { return CNames{.m_Names = {&p_Names.m_Str...}}; } // C
inline constexpr CStrData gc_Data;
inline constexpr auto gc_Index = fg_Index(gc_Data, CStrConst{gc_A}); // C
inline constexpr auto gc_Names = fg_Names(gc_Data, CStrConst{gc_A}); // C
constexpr auto fg_RunTime(CStrData const &_r) { return CNames{.m_Names = {&_r.m_Str}}; } // W constexpr runs at run time too
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: '_r' is given by reference to const, which callers trust not to be kept beyond the ca{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:75: warning: 'm_Names' is declared to point to what has static storage duration (DMibStaticStorage{{.*}}
CNames w07() { CStrData L; return fg_RunTime(L); } // C reported in the function
// A local array only lent, by the parameter's declaration alone with the option on (R146 (b)).
void fg_Take(DMibStaticStorage CD const *const (&_a)[2]);
void fg_SeenReads(CD const *const (&_a)[2]) { (void)_a[0]; }
void fg_SeenCasts(DMibCastsAwayConst CD const *const (&_a)[2]) { (void)_a[0]; }
void c08() { CD const *N[] = {&gc_A, &gc_A}; fg_SeenReads(N); fg_Take(N); } // C
void w08() { CD const *N[] = {&gc_A, &gc_A}; fg_SeenCasts(N); fg_Take(N); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: '_a' is declared to point to what has static storage duration (DMibStaticStorage), bu{{.*}}
