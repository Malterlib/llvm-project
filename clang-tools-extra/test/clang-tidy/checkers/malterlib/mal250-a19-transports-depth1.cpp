// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Assignment 19, Part B: the kinds of FINDING transports.py found at depth one (old engine reports, new silent), each
// fixed in one place: a reserved placement new's scalar initializer (the lowering of new), a block's copy of a
// reference (the lowering of a block), a default member initializer of a local class naming a local of the enclosing
// function (refused: the subset walk), a member of a template parameter object read (the lowering of a read); and in
// the constructions: a block capturing this while the object is made (refused: the subset walk).
#include "malterlib-actor-phase.h"
typedef char const *TV;
inline constexpr char gc_C = 'x';
DMibStaticStorage TV g_p = &gc_C;
struct CS { DMibStaticStorage TV m_p = &gc_C; TV m_q = &gc_C; };
void fg_Need(DMibStaticStorage TV _p);
inline void *operator new(__SIZE_TYPE__, void *_p) noexcept { return _p; }
template <typename T> struct TBox { T m; };
// A reserved placement new stores its scalar initializer where its pointer points.
void p1() { alignas(TV *) unsigned char b[sizeof(TV *)]; TV **p = new (b) TV *(&g_p); char L = 0; **p = &L; } // B a view of the slot stored by a placement new
// CHECK-MESSAGES: :[[@LINE-1]]:67: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void p2(CS &_s) { alignas(TV *) unsigned char b[sizeof(TV *)]; TV **p = new (b) TV *(&_s.m_p); (void)p; } // B
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void p3(TV _pF) { alignas(TV) unsigned char b[sizeof(TV)]; TV *p = new (b) TV(_pF); fg_Need(*p); } // B the value read back from it
// CHECK-MESSAGES: :[[@LINE-1]]:93: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may{{.*}}
void p4() { alignas(TV) unsigned char b[sizeof(TV)]; TV *p = new (b) TV(&gc_C); (void)p; } // C
// A block's copy of a reference refers to what the reference does.
void b1(CS &_s) { TV &rv = _s.m_p; ^{ char L = 0; rv = &L; }(); } // B written through the block's copy of a reference
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:36: warning: 'm_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void b2() { TV &rv = g_p; ^{ char L = 0; *&rv = &L; }(); } // B
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:49: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here ma{{.*}}
// A default member initializer of a local class that names a local of the enclosing function (aggregate
// initialization evaluates it in that function's frame) is not analysed.
void d1(CS &_s) { TV &rv = _s.m_p; struct It { TV *m = &rv; }; char L = 0; *It{}.m = &L; } // B (refused)
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'd1' is not analysed by the malterlib checks because it uses a local variable of the enclosing function in a defaul{{.*}}
void d2() { char L = 0; struct It { DMibStaticStorage TV m = &L; }; It x{}; (void)x; } // B (refused)
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'd2' is not analysed by the malterlib checks because it uses a local variable of the enclosing function in a defaul{{.*}}
void d3() { constexpr TV k = &gc_C; struct It { DMibStaticStorage TV m = k; }; It x{}; (void)x; } // C a constant
// A part of a template parameter object is a constant: what it designates.
template <auto V> constexpr auto fg_NTC1() { return V.m; }
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void t1() { char L = 0; *fg_NTC1<TBox<TV *>{&g_p}>() = &L; } // W where the template is named, and in it (a view of the slot returned)
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can'{{.*}}
template <auto V> constexpr auto fg_NTC2() { return V.m; }
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
void t2() { TV &rv = g_p; char L = 0; *fg_NTC2<TBox<TV *>{&rv}>() = &L; } // W where the template is named, and in it
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here wh{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:48: warning: 'g_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here where what it is set to can'{{.*}}
template <auto V> void fg_NTC3() { fg_Need(V.m); }
void t3() { fg_NTC3<TBox<TV>{&gc_C}>(); } // C
// A block that captures this while the object is made is not analysed (the hand-out of a closure under initialization
// is decided for lambdas).
struct S1 { int m_i; DMibStaticStorage TV m_p = &gc_C; S1() : m_i(({ ^{ fg_Need(m_p); }(); 0; })) {} }; // B (refused)
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'S1' is not analysed by the malterlib checks because it uses a block capturing this while the object is made; nothi{{.*}}
