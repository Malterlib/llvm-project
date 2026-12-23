// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// A construction between a removal and the clearing of a pointer declared DMibActorEntryCleared disturbs nothing when it runs no
// written code (R148, WrittenCode.cpp): neither a constructor that is written, nor one of an element that a list leaves out, a call in
// an initializer, or the end of a temporary made there. After the removal nothing that is made can read the pointer either: an initializer that loads it, by any way, or copies what holds it. W: reported, C: clean.
#include "malterlib-actor-phase.h"
using namespace NMib::NConcurrency;
struct CEnt { int m_i; };
using CList = NMib::NContainer::TCMap<int, CEnt>;
int fg_Number();
struct CPlain { int m_a; };
struct CEmpty { };
struct CWritten { CWritten(); int m_a; };
struct CCopied { CCopied(CCopied const &); int m_a; };
struct CCalls { int m_a = fg_Number(); };
struct CMany { CWritten m_a[2] = {}; };
struct CManyIn { CWritten m_a[2]; int m_n; };
struct CManyDeep { CManyIn m_In = {}; };
struct CManyRead { int m_n = CManyIn{}.m_n; };
struct CNumbers { int m_a[4] = {1}; CPlain m_b[2] = {}; };
struct CMade { CPlain m_Plain; CEmpty m_Empty; int *m_p = nullptr; };
struct CMadeOfWritten { CPlain m_Plain; CWritten m_Written; };
struct CHd { CWritten m_a[2] = {}; }; struct CHn { int m_a[2] = {}; };
struct CWd { int m_n = 0; ~CWd(); }; struct CWg { int m_n; CWg() = default; CWg(CWg const &); }; int fg_Number(); struct CMI { CWritten m_a[2]; int m_n; };
struct CD1 { int m_n = CWd{}.m_n; }; struct CD2 { int m_n = CMI{}.m_n; int m_k = 0; }; struct CD3 { int m_n = fg_Number(); }; struct CB1 : CWritten { }; struct CB2 : CHd { }; struct CU1 { union { int m_i = fg_Number(); float m_f; }; }; struct CU2 { union { int m_i = 3; float m_f; }; }; struct CV1 { CWritten m_c{}; }; struct CV2 { CWritten m_c; int m_n; }; struct CAr2 { CWritten m_a[2][2] = {}; }; struct CDs { int m_x; CWritten m_c; }; struct CDs2 { CDs m_d = {.m_x = 1}; }; struct CLm { int m_n = [] { return fg_Number(); }(); }; struct CLn { int m_n = sizeof(CWritten); int *m_p = nullptr; int m_k = 1 + 2; }; struct CEm { CWritten m_a[0]; }; struct CDd { int m_n = 0; ~CDd() = default; CWg m_g; }; struct CNw { int *m_p = new int[2]{}; }; struct CTr { int *m_p; int m_a[3]; };
struct CTwo { CPlain m_a, m_b; }; struct CFour { CTwo m_a, m_b; }; struct CFlags { unsigned m_a : 3 = 1; bool m_b = !false; }; struct CPart : CPlain { CFour m_f; char const *m_s = "x"; };
struct CStep { static int ms_n; int m_n = ms_n++; }; struct CPick { int m_n = sizeof(int) > 2 ? 1 : 2; int *m_p = &CStep::ms_n; }; struct CVol { int m_n = static_cast<int const volatile &>(CStep::ms_n); };
struct CInh : CWritten { using CWritten::CWritten; }; struct CStmt { int m_n = fg_Number() ? 1 : 2; }; struct CEnds { CWd m_d; }; struct CRef { int const &m_r = CStep::ms_n; };
struct CApp : CPhaseActor
{
	CList mp_L; DMibActorEntryCleared(mp_L) CEnt *mp_p = nullptr;
	CPlain mp_Plain; struct CHas { CList m_L; DMibActorEntryCleared(m_L) CEnt *m_p = nullptr; CPlain m_Part; } mp_Has; // W its copy holds the source's entry
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: 'CHas' declares 'm_p', a member declared to hold entries of 'm_L' (DMibActorEntryCleared), but its copy constructor has no body of its own, so a copy holds the source's entries; delete it or write it
	void c_1() { mp_p = nullptr; CPlain t = CPlain(); (void)t; mp_L.f_Clear(); } // C
	void c_2() { mp_p = nullptr; CEmpty t = CEmpty(); (void)t; mp_L.f_Clear(); } // C
	void c_3() { mp_p = nullptr; CPlain t = mp_Plain; (void)t; mp_L.f_Clear(); } // C a trivial copy
	void c_4() { mp_p = nullptr; CMade t = CMade(); (void)t; mp_L.f_Clear(); } // C made by the compiler of such ones
	void c_5() { int n = 1; mp_p = nullptr; auto l = [n, this] { return n; }; (void)l; mp_L.f_Clear(); } // C a closure
	void c_6() { mp_p = nullptr; CWritten t; (void)t; mp_L.f_Clear(); } // W written
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_7() { mp_p = nullptr; CMadeOfWritten t; (void)t; mp_L.f_Clear(); } // W a member's is written
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_8() { mp_p = nullptr; CCalls t{}; (void)t; mp_L.f_Clear(); } // W the initializer calls
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_9(CCopied const &_c) { mp_p = nullptr; auto l = [_c] { return _c.m_a; }; (void)l; mp_L.f_Clear(); } // W its capture's copy is written
// CHECK-MESSAGES: :[[@LINE-1]]:91: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_13() { mp_p = nullptr; CMany t; (void)t; mp_L.f_Clear(); } // W the elements an empty list leaves out
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_14() { mp_p = nullptr; auto t = CMany(); (void)t; mp_L.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:59: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_15() { mp_p = nullptr; CManyDeep t; (void)t; mp_L.f_Clear(); } // W in a member
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_16() { mp_p = nullptr; auto l = [t = CMany()] { (void)t; }; (void)l; mp_L.f_Clear(); } // W in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:78: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_17() { mp_p = nullptr; CManyRead t; (void)t; mp_L.f_Clear(); } // W in what an initializer reads from
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_18() { mp_p = nullptr; CNumbers t; (void)t; mp_L.f_Clear(); } // C numbers
	void c_10() { mp_L.f_Clear(); CPlain t = CPlain(); (void)t; mp_p = nullptr; } // C after it too
	void c_11() { mp_Has.m_L.f_Clear(); auto s = mp_Has; (void)s; mp_Has.m_p = nullptr; } // W a copy of what holds the pointer reads it
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void c_12() { mp_Has.m_L.f_Clear(); auto s = mp_Has.m_Part; (void)s; mp_Has.m_p = nullptr; } // C what is copied doesn't hold the pointer
	void r00() { mp_p = nullptr; CHd a; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r01() { mp_p = nullptr; CD1 a; mp_L.f_Remove(1); (void)a; } // W a temporary with a written destructor in an initializer
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r02() { mp_p = nullptr; CD1 a{}; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r03() { mp_p = nullptr; CD2 a; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r04() { mp_p = nullptr; CD2 a{}; mp_L.f_Remove(1); (void)a; } // W an aggregate, by its default initializer
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r05() { mp_p = nullptr; CD3 a; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r06() { mp_p = nullptr; CD3 a{}; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r07() { mp_p = nullptr; CB1 a; mp_L.f_Remove(1); (void)a; } // W a base
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r08() { mp_p = nullptr; CB2 a; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r09() { mp_p = nullptr; CB2 a{}; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r10() { mp_p = nullptr; CU1 a; mp_L.f_Remove(1); (void)a; } // W a union
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r11() { mp_p = nullptr; CU2 a; mp_L.f_Remove(1); (void)a; } // C
	void r12() { mp_p = nullptr; CV1 a; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r13() { mp_p = nullptr; CV2 a{}; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r14() { mp_p = nullptr; CV2 a; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r15() { mp_p = nullptr; CAr2 a; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r16() { mp_p = nullptr; CDs2 a; mp_L.f_Remove(1); (void)a; } // W a designated one
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r17() { mp_p = nullptr; CLm a; mp_L.f_Remove(1); (void)a; } // W a closure run
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r18() { mp_p = nullptr; CLn a; mp_L.f_Remove(1); (void)a; } // C
	void r19() { mp_p = nullptr; CDd a; mp_L.f_Remove(1); (void)a; } // C
	void r21() { mp_p = nullptr; CNw a; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r22() { mp_p = nullptr; CTr a; mp_L.f_Remove(1); (void)a; } // C
	void r23() { mp_p = nullptr; CTr a{}; mp_L.f_Remove(1); (void)a; } // C
	void r24() { mp_p = nullptr; CWritten a[2] = {}; mp_L.f_Remove(1); (void)a; } // W a local array
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r25() { mp_p = nullptr; CHd a[2] = {}; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r26() { mp_p = nullptr; CHn a[2] = {}; mp_L.f_Remove(1); (void)a; } // C
	void r28() { mp_p = nullptr; CMI a{}; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void r29() { mp_p = nullptr; CMI a{.m_n = 1}; mp_L.f_Remove(1); (void)a; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void s01() { mp_p = nullptr; auto l = [m = [t = CHd()] { (void)t; }] { }; mp_L.f_Remove(1); (void)l; } // W a closure in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:76: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void s02() { mp_p = nullptr; int n = CMI{}.m_n; mp_L.f_Remove(1); (void)n; } // W a temporary in the body
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void s03() { mp_p = nullptr; CHd const &a = CHd(); mp_L.f_Remove(1); (void)a; } // W extended
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void s04() { mp_p = nullptr; auto l = [n = CMI{}.m_n] { }; mp_L.f_Remove(1); (void)l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void s05() { mp_p = nullptr; auto l = [n = CWd{}.m_n] { }; mp_L.f_Remove(1); (void)l; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void s06() { mp_p = nullptr; auto l = [n = 1] { }; mp_L.f_Remove(1); (void)l; } // C
	void s07(int n = CMI{}.m_n) { mp_p = nullptr; mp_L.f_Remove(1); (void)n; } // C
	void t01() { mp_p = nullptr; CPart t; (void)t; mp_L.f_Clear(); } // C a base, members of members
	void t02() { mp_p = nullptr; CFlags t; (void)t; mp_L.f_Clear(); } // C
	void t03() { mp_p = nullptr; CPick t; (void)t; mp_L.f_Clear(); } // C
	void t04() { mp_p = nullptr; CStep t; (void)t; mp_L.f_Clear(); } // W a store in an initializer
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t05() { mp_p = nullptr; CVol t; (void)t; mp_L.f_Clear(); } // C
	void t06() { mp_p = nullptr; CStmt t; (void)t; mp_L.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t07() { mp_p = nullptr; CTwo t(CPlain{1}); (void)t; mp_L.f_Clear(); } // C a list in parentheses
	void t08() { mp_p = nullptr; CManyIn t({}, 1); (void)t; mp_L.f_Clear(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t09(CPlain _v) { mp_p = nullptr; auto l = [v = NMib::fg_Move(_v)] { (void)v; }; (void)l; mp_L.f_Clear(); } // C a move
	void t10(int _n) { mp_p = nullptr; auto l = [n = ++_n] { (void)n; }; (void)l; mp_L.f_Clear(); } // C a step of a local
	void t11(CFour const &_f) { mp_p = nullptr; auto l = [_f] { return _f.m_a.m_a.m_a; }; (void)l; mp_L.f_Clear(); } // C
	void t12() { mp_Has.m_p = nullptr; auto s = mp_Has.m_Part; (void)s; mp_Has.m_L.f_Clear(); } // C before the removal
	void t13() { mp_p = nullptr; CPlain a[3]{}; auto [x, y, z] = a; (void)x; mp_L.f_Clear(); } // C an array and its copy
	void t14() { mp_p = nullptr; CRef t; (void)t; mp_L.f_Clear(); } // C
	void t15() { mp_p = nullptr; CFour a, b = a; (void)b; mp_L.f_Clear(); } // C
	void t16() { mp_L.f_Clear(); CPart t, u = t; (void)u; mp_p = nullptr; } // C after it
	void t17() { mp_L.f_Clear(); CMany t; (void)t; mp_p = nullptr; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'mp_L' loses an entry here, but 'mp_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t18() { mp_Has.m_L.f_Clear(); auto l = [s = mp_Has] { (void)s; }; (void)l; mp_Has.m_p = nullptr; } // W read by a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
// What an initializer reads after the removal.
namespace NRead
{
using CList = NMib::NContainer::TCMap<int, CEnt>; struct CPl { int m_a; }; inline CEnt *g_pE; inline int g_n;
struct CH { CList m_L; DMibActorEntryCleared(m_L) CEnt *m_p = nullptr; }; struct CSm { CEnt *m_q; int m_n; }; inline CH *g_pH; inline CH g_H; inline CH &g_rH = g_H;
// CHECK-MESSAGES: :[[@LINE-1]]:8: warning: 'CH' declares 'm_p', a member declared to hold entries of 'm_L' (DMibActorEntryCleared), but its copy constructor has no body of its own, so a copy holds the source's entries; delete it or write it
struct R1 : CPl { CEnt *m_e = g_pH->m_p; }; struct R3 : CPl { CSm m_s = CSm{g_pH->m_p, 1}; }; struct R4 : CPl { int m_n = g_pH->m_p->m_i; }; struct R5 : CPl { CEnt *m_e[2] = {g_pH->m_p, nullptr}; }; struct R6 : CPl { bool m_b = g_pH->m_p != nullptr; }; struct R7 : CPl { CEnt *&m_r = g_pH->m_p; };
// CHECK-MESSAGES: :[[@LINE-1]]:285: warning: 'm_p' is declared to point to an entry of 'm_L' and to be cleared with it (DMibActorEntryCleared), but is changed or given here where what is put in it can't be told; put in it only entries of 'm_L', or null
struct CHv { CH m_h; }; struct CHd : CH { }; 
inline CPl g_Pl; struct S1 : CPl { CH m_h = *g_pH; }; struct S2 : CPl { CHv m_h = {*g_pH}; }; struct S3 : CPl { CH m_a[1] = {*g_pH}; }; struct S4 { R1 m_r; }; struct S5 { R1 m_a[2]; }; struct S6 : CPl { void const *m_v = static_cast<void const *>(g_pH->m_p); }; struct S7 : CPl { CEnt &m_r = *g_pH->m_p; }; struct S8 : CPl { int m_n = g_pH->m_p ? 1 : 2; }; inline CEnt **g_ppE = &g_H.m_p; struct S9 : CPl { CEnt *m_e = *g_ppE; }; struct S10 : CPl { CEnt *m_e = g_rH.m_p; }; struct S11 : CPl { int m_n = g_n; CEnt *m_o = g_pE; }; struct S12 : CPl { CPl m_c = g_Pl; int m_k = g_Pl.m_a; }; struct S13 : CPl { CEnt *const *m_pp = &g_pH->m_p; }; struct S14 : CPl { decltype([q = 1] { return q; }) *m_l = nullptr; int m_z = sizeof(g_pH->m_p); };
// CHECK-MESSAGES: :[[@LINE-1]]:380: warning: 'm_p' is declared to point to an entry of 'm_L' and to be cleared with it (DMibActorEntryCleared), but is changed or given here where what is put in it can't be told; put in it only entries of 'm_L', or null
struct CSt { CEnt *m_o; int m_k; CEnt *m_a[2]; }; inline CSt *g_pS; inline CEnt *g_aE[2]; inline CEnt *const &g_rE = g_H.m_p; inline int const &g_rN = g_n; inline int *g_pN; union CUn { CEnt *m_a; CEnt *m_b; }; inline CUn *g_pU;
struct T1 : CPl { CEnt *m_e = g_pS->m_o; int m_k = g_pS->m_k; CEnt *m_f = g_pS->m_a[1]; }; struct T2 : CPl { CEnt *m_e = g_aE[1]; }; struct T3 : CPl { CEnt *m_e = g_ppE[1]; }; struct T4 : CPl { CEnt *m_e = g_rE; }; struct T5 : CPl { int m_e = g_rN + *g_pN; };
struct T6 : CPl { long m_e = *reinterpret_cast<long *>(&g_pH->m_p); }; struct T7 : CPl { CEnt *m_e = reinterpret_cast<CSm *>(g_pH)->m_q; }; struct T8 : CPl { CEnt *m_e = g_pU->m_b; }; struct T9 : CPl { CEnt *m_a = nullptr; CEnt *m_b = m_a; }; struct T10 : CPl { CEnt *m_e = (g_n ? g_pH : &g_H)->m_p; };
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: 'm_p' is declared to point to an entry of 'm_L' and to be cleared with it (DMibActorEntryCleared), but is changed or given here where what is put in it can't be told; put in it only entries of 'm_L', or null
struct T11 : CPl { char m_c = *reinterpret_cast<char *>(&g_pH->m_p); }; struct T12 : CPl { char m_c = "ab"[1]; }; struct T13 : CPl { CH m_h; int m_n = 1; }; struct T14 : T1 { T9 m_m; }; struct T15 : CPl { CEnt *m_e = g_n ? g_pH->m_p : nullptr; };
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: 'm_p' is declared to point to an entry of 'm_L' and to be cleared with it (DMibActorEntryCleared), but is changed or given here where what is put in it can't be told; put in it only entries of 'm_L', or null
struct CApp : CPhaseActor
{
	void r01() { g_pH->m_L.f_Clear(); R1 t; (void)t; g_pH->m_p = nullptr; } // W read after
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void q01() { g_pH->m_p = nullptr; R1 t; (void)t; g_pH->m_L.f_Clear(); } // C read before
	void r03() { g_pH->m_L.f_Clear(); R3 t; (void)t; g_pH->m_p = nullptr; } // W read after
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void q03() { g_pH->m_p = nullptr; R3 t; (void)t; g_pH->m_L.f_Clear(); } // C read before
	void r04() { g_pH->m_L.f_Clear(); R4 t; (void)t; g_pH->m_p = nullptr; } // W read after
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void q04() { g_pH->m_p = nullptr; R4 t; (void)t; g_pH->m_L.f_Clear(); } // C read before
	void r05() { g_pH->m_L.f_Clear(); R5 t; (void)t; g_pH->m_p = nullptr; } // W read after
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void q05() { g_pH->m_p = nullptr; R5 t; (void)t; g_pH->m_L.f_Clear(); } // C read before
	void r06() { g_pH->m_L.f_Clear(); R6 t; (void)t; g_pH->m_p = nullptr; } // W read after
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void q06() { g_pH->m_p = nullptr; R6 t; (void)t; g_pH->m_L.f_Clear(); } // C read before
	void s01() { g_pH->m_L.f_Clear(); S1 t; (void)t; g_pH->m_p = nullptr; } // W copies what holds it
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u01() { g_pH->m_L.f_Clear(); auto l = [t = S1()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W copies what holds it, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v01() { g_pH->m_p = nullptr; S1 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s02() { g_pH->m_L.f_Clear(); S2 t; (void)t; g_pH->m_p = nullptr; } // W in a list
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u02() { g_pH->m_L.f_Clear(); auto l = [t = S2()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W in a list, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v02() { g_pH->m_p = nullptr; S2 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s03() { g_pH->m_L.f_Clear(); S3 t; (void)t; g_pH->m_p = nullptr; } // W in an array
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u03() { g_pH->m_L.f_Clear(); auto l = [t = S3()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W in an array, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v03() { g_pH->m_p = nullptr; S3 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s04() { g_pH->m_L.f_Clear(); S4 t; (void)t; g_pH->m_p = nullptr; } // W a member that reads it
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u04() { g_pH->m_L.f_Clear(); auto l = [t = S4()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W a member that reads it, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v04() { g_pH->m_p = nullptr; S4 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s05() { g_pH->m_L.f_Clear(); S5 t; (void)t; g_pH->m_p = nullptr; } // W elements that do
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u05() { g_pH->m_L.f_Clear(); auto l = [t = S5()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W elements that do, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v05() { g_pH->m_p = nullptr; S5 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s06() { g_pH->m_L.f_Clear(); S6 t; (void)t; g_pH->m_p = nullptr; } // W by a cast
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u06() { g_pH->m_L.f_Clear(); auto l = [t = S6()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W by a cast, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v06() { g_pH->m_p = nullptr; S6 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s07() { g_pH->m_L.f_Clear(); S7 t; (void)t; g_pH->m_p = nullptr; } // W a reference to the entry
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u07() { g_pH->m_L.f_Clear(); auto l = [t = S7()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W a reference to the entry, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v07() { g_pH->m_p = nullptr; S7 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s08() { g_pH->m_L.f_Clear(); S8 t; (void)t; g_pH->m_p = nullptr; } // W tested
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u08() { g_pH->m_L.f_Clear(); auto l = [t = S8()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W tested, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v08() { g_pH->m_p = nullptr; S8 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s09() { g_pH->m_L.f_Clear(); S9 t; (void)t; g_pH->m_p = nullptr; } // W by a pointer to it
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u09() { g_pH->m_L.f_Clear(); auto l = [t = S9()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W by a pointer to it, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v09() { g_pH->m_p = nullptr; S9 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s10() { g_pH->m_L.f_Clear(); S10 t; (void)t; g_pH->m_p = nullptr; } // W by a reference to the holder
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void u10() { g_pH->m_L.f_Clear(); auto l = [t = S10()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // W by a reference to the holder, in a capture
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void v10() { g_pH->m_p = nullptr; S10 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s11() { g_pH->m_L.f_Clear(); S11 t; (void)t; g_pH->m_p = nullptr; } // C other values
	void u11() { g_pH->m_L.f_Clear(); auto l = [t = S11()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // C other values, in a capture
	void v11() { g_pH->m_p = nullptr; S11 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s12() { g_pH->m_L.f_Clear(); S12 t; (void)t; g_pH->m_p = nullptr; } // C other values
	void u12() { g_pH->m_L.f_Clear(); auto l = [t = S12()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // C other values, in a capture
	void v12() { g_pH->m_p = nullptr; S12 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s13() { g_pH->m_L.f_Clear(); S13 t; (void)t; g_pH->m_p = nullptr; } // C its address
	void u13() { g_pH->m_L.f_Clear(); auto l = [t = S13()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // C its address, in a capture
	void v13() { g_pH->m_p = nullptr; S13 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void s14() { g_pH->m_L.f_Clear(); S14 t; (void)t; g_pH->m_p = nullptr; } // C not evaluated
	void u14() { g_pH->m_L.f_Clear(); auto l = [t = S14()] { (void)t; }; (void)l; g_pH->m_p = nullptr; } // C not evaluated, in a capture
	void v14() { g_pH->m_p = nullptr; S14 t; (void)t; g_pH->m_L.f_Clear(); } // C before the removal
	void t1() { g_pH->m_L.f_Clear(); T1 t; (void)t; g_pH->m_p = nullptr; } // C other members
	void t2() { g_pH->m_L.f_Clear(); T2 t; (void)t; g_pH->m_p = nullptr; } // C an element of a variable
	void t3() { g_pH->m_L.f_Clear(); T3 t; (void)t; g_pH->m_p = nullptr; } // W an element of what a pointer points to
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t4() { g_pH->m_L.f_Clear(); T4 t; (void)t; g_pH->m_p = nullptr; } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t5() { g_pH->m_L.f_Clear(); T5 t; (void)t; g_pH->m_p = nullptr; } // C a number by its type
	void t6() { g_pH->m_L.f_Clear(); T6 t; (void)t; g_pH->m_p = nullptr; } // W as a number
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t7() { g_pH->m_L.f_Clear(); T7 t; (void)t; g_pH->m_p = nullptr; } // W as another class
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t8() { g_pH->m_L.f_Clear(); T8 t; (void)t; g_pH->m_p = nullptr; } // W a union can't be told
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t9() { g_pH->m_L.f_Clear(); T9 t; (void)t; g_pH->m_p = nullptr; } // C its own members
	void t10() { g_pH->m_L.f_Clear(); T10 t; (void)t; g_pH->m_p = nullptr; } // W of one of two
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t11() { g_pH->m_L.f_Clear(); T11 t; (void)t; g_pH->m_p = nullptr; } // W a byte of it
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void t12() { g_pH->m_L.f_Clear(); T12 t; (void)t; g_pH->m_p = nullptr; } // C text
	void t13() { g_pH->m_L.f_Clear(); T13 t; (void)t; g_pH->m_p = nullptr; } // C a new holder
	void t14() { g_pH->m_L.f_Clear(); T14 t; (void)t; g_pH->m_p = nullptr; } // C a base and a member
	void t15() { g_pH->m_L.f_Clear(); T15 t; (void)t; g_pH->m_p = nullptr; } // W on one way
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b1() { CH h; h.m_L.f_Clear(); auto b = ^{ (void)h; }; (void)b; h.m_p = nullptr; } // W copied into a block
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
	void b2() { CH h; int n = 1; h.m_L.f_Clear(); auto b = ^{ (void)n; }; (void)b; h.m_p = nullptr; } // C
	void b3(CCopied const &_c) { CCopied c = _c; g_pH->m_p = nullptr; auto b = ^{ (void)c; }; (void)b; g_pH->m_L.f_Clear(); } // W its copy is written
// CHECK-MESSAGES: :[[@LINE-1]]:101: warning: 'm_L' loses an entry here, but 'm_p', declared to be cleared with the entry it points to (DMibActorEntryCleared), isn't set to null on every way to it with nothing that can set it again between, or on every way from it before anything can read it (names rule N4)
};
}
