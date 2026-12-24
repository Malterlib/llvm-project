// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true, malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A local declared before what its callbacks refer to, whose end can run them (it joins its threads, or keeps a callable by its
// declaration): when an exception leaves, or at the end of the scope, the later local ends first (DEFINITION-2 7.5.2, 7.5.4a; R81,
// R82 Q57). Declared last it is clean. From the framework: a handler whose destructor joins threads.
#define KEEPS [[clang::annotate("malterlib-keeps-argument")]]
#define COPIES [[clang::annotate("malterlib-keeps-copy-of-argument")]]
struct CLock { CLock(); ~CLock(); void f_Use(); };
template <typename t_F> struct TCFn;
template <typename t_R> struct TCFn<t_R ()> { TCFn(); template <typename t_F> TCFn(KEEPS t_F const &_f) : m_p(new t_F(_f)) {} TCFn(TCFn const &); ~TCFn(); void *m_p; };
struct CParams { TCFn<void ()> m_f; };
struct CHandler { CHandler(); ~CHandler(); void f_Add(CParams const &_p); void f_AddKeeps(COPIES CParams const &_p); void f_AddItself(KEEPS CParams const &_p); void f_AddFn(TCFn<void ()> const &_f); void f_AddFnKeeps(COPIES TCFn<void ()> const &_f); void f_BlockOnExit(); };
void fg_CanThrow();
void a1() { CHandler H; CLock L; CParams P; P.m_f = TCFn<void ()>([&] { L.f_Use(); }); H.f_Add(P); fg_CanThrow(); H.f_BlockOnExit(); } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a2() { CHandler H; CLock L; CParams P; P.m_f = TCFn<void ()>([&] { L.f_Use(); }); H.f_AddKeeps(P); fg_CanThrow(); H.f_BlockOnExit(); } // W declared
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a3() { CLock L; CHandler H; CParams P; P.m_f = TCFn<void ()>([&] { L.f_Use(); }); H.f_AddKeeps(P); fg_CanThrow(); H.f_BlockOnExit(); } // W known false until 7.2.1g (R248): the handler last
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void a4() { CLock L; CHandler H; CParams P; P.m_f = TCFn<void ()>([&] { L.f_Use(); }); H.f_Add(P); fg_CanThrow(); H.f_BlockOnExit(); } // W known: the content given to an undeclared parameter to const leaves (R75 (a), R86); the handler last
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b1() { CHandler H; CLock L; H.f_AddFn([&] { L.f_Use(); }); fg_CanThrow(); H.f_BlockOnExit(); } // W undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b2() { CHandler H; CLock L; H.f_AddFnKeeps([&] { L.f_Use(); }); fg_CanThrow(); H.f_BlockOnExit(); } // W declared
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void b3() { CLock L; CHandler H; H.f_AddFnKeeps([&] { L.f_Use(); }); fg_CanThrow(); H.f_BlockOnExit(); } // W known false until 7.2.1g (R248): the handler last
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c1() { CHandler H; CLock L; auto f = [&] { CParams P; P.m_f = TCFn<void ()>([&] { L.f_Use(); }); H.f_AddKeeps(P); }; f(); fg_CanThrow(); H.f_BlockOnExit(); } // W declared, in a closure in place
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void c2() { CLock L; CHandler H; auto f = [&] { CParams P; P.m_f = TCFn<void ()>([&] { L.f_Use(); }); H.f_AddKeeps(P); }; f(); fg_CanThrow(); H.f_BlockOnExit(); } // W known false until 7.2.1g (R248): the same, the handler last
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// (d) the parameters object is the result of a call that is given the callback (RunAllTests.cpp:1510, Doxygen.cpp:535)
CParams fg_Make([[clang::annotate("malterlib-returns-part", "")]] TCFn<void ()> const &_f);
CParams fg_MakeU(TCFn<void ()> const &_f);
void d1() { CHandler H; CLock L; CParams P = fg_Make([&] { L.f_Use(); }); H.f_Add(P); fg_CanThrow(); H.f_BlockOnExit(); } // ? a closure in what a call gives, not followed on: undeclared
void d2() { CHandler H; CLock L; CParams P = fg_Make([&] { L.f_Use(); }); H.f_AddKeeps(P); fg_CanThrow(); H.f_BlockOnExit(); } // ? a closure in what a call gives, not followed on: declared
void d3() { CLock L; CHandler H; CParams P = fg_Make([&] { L.f_Use(); }); H.f_AddKeeps(P); fg_CanThrow(); H.f_BlockOnExit(); } // C the handler last
void d8() { CLock L; CHandler H; CParams P = fg_Make([&] { L.f_Use(); }); H.f_AddItself(P); H.f_BlockOnExit(); } // ? a closure in what a call gives, not followed on: it keeps a reference to P, which ends first (R121)
void d4() { CHandler H; CLock L; auto f = [&] { CParams P = fg_Make([&L] { L.f_Use(); }); H.f_Add(P); }; f(); fg_CanThrow(); H.f_BlockOnExit(); } // ? a closure in what a call gives, not followed on: undeclared, in a closure in place
void d5() { CLock L; CParams P = fg_Make([&] { L.f_Use(); }); } // C the result stays
CParams d6() { CLock L; CParams P = fg_Make([&] { L.f_Use(); }); return P; } // W the result is returned
// CHECK-MESSAGES: :[[@LINE-1]]:73: warning: 'L' ends with its scope, but what a call gives back of it by{{.*}}
void d7() { CLock L; int n = 1; CLock const *pL = &L; CParams P = fg_Make([&L, n, pL] { L.f_Use(); (void)n; (void)pL; }); } // C captures of each kind
// Views put in a local declared before what they refer to.
struct CD { int m_V = 0; };
struct CTxt { CTxt(); CTxt(CTxt const &); ~CTxt(); char *m_s; };
struct CItem { CTxt m_Name; CD *m_pTarget = nullptr; };
struct CGuard { ~CGuard(); CD *m_p = nullptr; };
struct CHasGuard { CTxt m_Name; CGuard m_Guard; };
void e1() { CItem I; CD D; I.m_pTarget = &D; } // C a name beside a raw pointer: nobody reads it
void e2() { CGuard G; CD D; G.m_p = &D; } // W its destructor can
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void e3() { CHasGuard H; CD D; H.m_Guard.m_p = &D; } // W that of the member that holds it
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void e4() { CD D; CGuard G; G.m_p = &D; } // C declared after it
void e5() { CD *p; CD D; p = &D; (void)p; } // C a pointer
// The holder in the body of a closure in place: what the closure captured, its copy and its parameters end after it.
struct CObj { CObj(); CObj(CObj const &); void f_Get() const; int m_V = 0; };
template <typename t_F> struct TCHold { t_F m_f; TCHold(KEEPS t_F const &_f) : m_f(_f) {} ~TCHold() {} };
template <typename t_F> TCHold<t_F> fg_Hold([[clang::annotate("malterlib-returns-part", "")]] t_F const &_f) { return TCHold<t_F>(_f); }
void h2() { CObj Root; [&] { auto H = fg_Hold([&] { Root.f_Get(); }); (void)H; }(); } // C
void h3() { CObj Root; [=] { auto H = fg_Hold([&] { Root.f_Get(); }); (void)H; }(); } // C
void h4() { CObj Root; [=] { auto H = fg_Hold([&] { Root.f_Get(); }); }(); } // C
void h5() { CObj Root; [Root] { auto H = fg_Hold([&Root] { Root.f_Get(); }); (void)H; }(); } // C
void h6() { CObj Root; [c = Root] { auto H = fg_Hold([&c] { c.f_Get(); }); (void)H; }(); } // C
void h7() { CObj Root; [=] { TCHold H([&] { Root.f_Get(); }); (void)H; }(); } // C
void h8() { CObj Root; [=]() mutable { auto H = fg_Hold([&] { Root.f_Get(); }); (void)H; }(); } // C
void h9(CObj _Root) { auto H = fg_Hold([&] { _Root.f_Get(); }); (void)H; } // C
void h10() { CObj Root; auto H = fg_Hold([&] { Root.f_Get(); }); auto H2 = H; (void)H2; } // C a copy that ends before it too
struct CElem { CElem *m_pParent; };
struct CElemMap { CElemMap(); CElemMap(CElemMap const &); ~CElemMap(); [[clang::annotate("malterlib-returns-part", "")]] CElem &operator [] (int _i); CElem **m_p; };
void h11(CElemMap &_W) { [=]() mutable { CElem E; auto &G = _W[0]; G.m_pParent = &E; }(); } // C the closure's own copy ends after E, but an element of it reads nothing
void h12() { CElemMap Rules; CElemMap Builds; Builds[0].m_pParent = &Rules[0]; } // C declared after it
void h13() { CElemMap Builds; CElemMap Rules; Builds[0].m_pParent = &Rules[0]; } // C an element that writes no destructor reads nothing
void h14() { CElemMap Rules; CElemMap Builds; auto l = [&]() -> CElemMap & { return Rules; }; auto &r = l(); Builds[0].m_pParent = &r[0]; } // C an undeclared result is no view of the closure
// An owner by its member's declaration: the owned object's end is asked.
struct CRaw { CD *m_p = nullptr; };
struct CRawD { CD *m_p = nullptr; ~CRawD(); };
struct COwnR { [[clang::annotate("malterlib-owned-part")]] CRaw *m_p; COwnR(); ~COwnR(); };
struct COwnD { [[clang::annotate("malterlib-owned-part")]] CRawD *m_p; COwnD(); ~COwnD(); };
struct COwnBeside { [[clang::annotate("malterlib-owned-part")]] CRaw *m_p; CD *m_pView; COwnBeside(); ~COwnBeside(); };
extern bool g_b;
struct CPtrs { ~CPtrs(); void f_Ptr(KEEPS CD const *_p); CD const **m_pp; };
void i1() { COwnR u; CD D; u.m_p->m_p = &D; } // C nobody reads it
void i2() { COwnD u; CD D; u.m_p->m_p = &D; } // W the owned object's destructor can
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void i3() { COwnBeside u; CD D; u.m_pView = &D; } // W a pointer beside the owned one: the written destructor can read it
// CHECK-MESSAGES: :[[@LINE-1]]:45: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
struct I4 { COwnR m_u; CD m_D; void f() { m_u.m_p->m_p = &m_D; } }; // C the member twin
void i5() { CPtrs H; CD D; H.f_Ptr(g_b ? &D : nullptr); } // W one arm
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'D' ends with its scope, but what refers to it is kept here {{.*}}
void i6() { CPtrs H; CD A, B; CD const *p = g_b ? &A : &B; H.f_Ptr(p); } // W both arms
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: 'A' ends with its scope, but what refers to it is kept here {{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:68: warning: 'B' ends with its scope, but what refers to it is kept here {{.*}}
inline CParams g_Params;
void j1() { CLock L; CParams P; CParams Q = P; P.m_f = TCFn<void ()>([&] { L.f_Use(); }); g_Params = Q; } // W a written copy that declares nothing keeps no order (R127 Q109)
// CHECK-MESSAGES: :[[@LINE-1]]:71: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void j2() { CLock L; CParams P; P.m_f = TCFn<void ()>([&] { L.f_Use(); }); CParams Q = P; g_Params = Q; } // W copied after
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// A function object whose copy is declared: the copy is a holder itself.
struct CDFn { CDFn(); template <typename t_F> CDFn(KEEPS t_F const &_f) : m_p(new t_F(_f)) {} CDFn(COPIES CDFn const &); ~CDFn(); void f_Call(); void *m_p; };
struct CDParams { CDFn m_f; };
struct CDWritten { CDFn m_f; ~CDWritten(); };
inline CDParams g_DParams; inline CDFn g_DFn;
#define PUT P.m_f = CDFn([&] { L.f_Use(); })
void k1() { CLock L; CDParams P; CDParams Q = P; PUT; g_DParams = Q; } // W known false until 7.2.1g (R248): copied before it was put in
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void k2() { CLock L; CDParams P; PUT; CDParams Q = P; CDParams R = Q; } // W known false until 7.2.1g (R248): the copies stay
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void k3() { CLock L; CDParams P; PUT; CDParams Q = P; g_DParams = Q; } // W copied after
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void k4() { CLock L; CDParams P; PUT; CDParams Q = P; auto l = [&r = Q] { g_DParams = r; }; l(); } // W out of the copy, by an init capture
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void k5() { CLock L; CDParams P; PUT; CDParams Q = P; auto &[f] = Q; g_DFn = f; } // W by a binding of the copy
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:78: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void k6() { CLock L; CDParams P; PUT; auto [f] = P; g_DFn = f; } // W by a binding that is the copy
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:61: warning: 'L' ends with its scope, but what is kept here refers to it {{.*}}
void k7() { CLock L; CDWritten P; PUT; } // W its written destructor can copy it out
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void k8() { struct CLocal { CDFn m_f; CLock m_D; } P; P.m_f = CDFn([p = &P.m_D] { p->f_Use(); }); } // W the order of its members
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: 'm_D' ends before 'm_f' when their object is destroyed, since it is made after it,{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:73: warning: 'P' ends with its scope, but a view of it (its address, a re{{.*}}
// Holders that are copied into each other have one answer.
#define PUTIN(d_P) d_P.m_f = CDFn([&] { L.f_Use(); })
void l1() { CLock L; CDParams A, B, C; PUTIN(A); B = A; C = B; A = C; } // W known false until 7.2.1g (R248): a ring
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void l2() { CLock L; CDParams A, B, C; PUTIN(A); B = A; C = B; A = C; g_DParams = B; } // W out of the ring
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void l3() { CDParams C; CLock L; CDParams A, B; PUTIN(A); B = A; C = B; A = C; } // W the one that ends last
// CHECK-MESSAGES: :[[@LINE-1]]:49: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void l4() { CLock L; CDParams A, B, C, D; PUTIN(A); B = A; A = B; C = B; D = C; C = D; g_DParams = D; } // W out of a second ring
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void l5() { CLock L; CDParams A, B, C, D; PUTIN(C); B = A; A = B; C = B; D = C; C = D; g_DParams = A; } // W known false until 7.2.1g (R248): put into the second, out of the first
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void l6() { CLock L; CDParams C, D, E; D = C; E = D; PUTIN(C); g_DParams = E; } // W known false until 7.2.1g (R248): two copies from before it was put in
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void l7() { CLock L; CDParams C, D; D = C; PUTIN(C); D = C; g_DParams = D; } // W copied before and after
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void l8() { CDParams D; CLock L; CDParams C; D = C; PUTIN(C); } // W known false until 7.2.1g (R248): D ends last, but was copied before
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// A holder's copy in a member of a local whose destructor, written by hand, can give it out.
struct CGives { CDParams m_P; ~CGives() { g_DParams = m_P; } }; struct CAround { CGives m_G; int m_n; }; struct CKeepsIt { CDParams m_P; };
struct COther { COther(); ~COther(); }; struct CBeside { COther m_O; CDParams m_P; }; struct CDerived : CDParams { ~CDerived(); };
void m1() { CLock L; CDParams A; PUTIN(A); CGives B; B.m_P = A; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m2() { CLock L; CDParams A; PUTIN(A); CAround B; B.m_G.m_P = A; } // W a class between
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m3() { CLock L; CDParams A; PUTIN(A); CGives B; auto &r = B.m_P; r = A; } // W by a reference
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m4() { CLock L; CDParams A; PUTIN(A); CDerived B; static_cast<CDParams &>(B) = A; } // W its base
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m5() { CLock L; CDParams A; PUTIN(A); CDParams C; C = A; CGives B; B.m_P = C; } // W through a copy
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m6() { CLock L; CDParams A; PUTIN(A); { CGives B; B.m_P = A; } } // W in a scope inside
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m7() { CLock L; CDParams A; PUTIN(A); CKeepsIt B; B.m_P = A; } // W known false until 7.2.1g (R248): no written destructor
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m8() { CLock L; CDParams A; PUTIN(A); CBeside B; B.m_P = A; } // W known false until 7.2.1g (R248): that of another member
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void m9() { CLock L; CDParams A; CGives B; B.m_P = A; PUTIN(A); } // W known false until 7.2.1g (R248): copied before it was put in
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// The same whatever the form of what is copied in: the holder, a part of it, or what it was copied into.
struct CTwo { CKeepsIt m_K; }; struct CMany { CDParams m_a[2]; }; struct CGivesFn { CDFn m_f; ~CGivesFn(); }; struct CGivesRaw { void *m_p; ~CGivesRaw(); };
struct CTakes { CDParams m_i; void f_Set(KEEPS COPIES CDParams const &_p); }; struct CGivesTaken { CTakes m_T; ~CGivesTaken(); };
#define HOLDS CLock L; CDParams A; PUTIN(A)
void n1() { HOLDS; CKeepsIt D; D.m_P = A; CGives B; B.m_P = D.m_P; } // W out of a member of another local
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void n2() { HOLDS; CTwo D; D.m_K.m_P = A; CGives B; B.m_P = D.m_K.m_P; } // W two members down
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void n3() { HOLDS; CMany D; D.m_a[1] = A; CGives B; for (auto &e : D.m_a) { B.m_P = e; } } // W out of the elements
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void n4() { HOLDS; CKeepsIt D; D.m_P = A; auto &r = D.m_P; CGives B; B.m_P = r; } // W by a reference to the member
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void n5() { HOLDS; CKeepsIt D; D.m_P = A; CGives B; B.m_P = static_cast<CDParams &&>(D.m_P); } // W moved
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void n6() { HOLDS; auto *p = &A; CGives B; B.m_P = *p; } // W by a pointer
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void n7() { HOLDS; CDParams E; CGives B; B.m_P = g_b ? E : A; } // W one arm
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void n8() { HOLDS; CGivesFn B; B.m_f = A.m_f; } // W a part of the holder
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void n9() { HOLDS; CGives B; B.m_P.m_f = A.m_f; } // W a part into a part
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void o1() { HOLDS; CGivesRaw B; B.m_p = A.m_f.m_p; } // W a pointer it keeps
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void o2() { HOLDS; CGivesTaken B; B.m_T.f_Set(A); } // W by a member function of the member
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void o3() { HOLDS; CKeepsIt D; CGives B; B.m_P = D.m_P; } // W known false until 7.2.1g (R248): D was given nothing
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void o4() { HOLDS; CKeepsIt D; D.m_P = A; CKeepsIt B; B.m_P = D.m_P; } // W known false until 7.2.1g (R248): no written destructor
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void o5() { CLock L; CDParams A; CKeepsIt D; D.m_P = A; CGives B; B.m_P = D.m_P; PUTIN(A); } // W known false until 7.2.1g (R248): copied before it was put in
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
// Given straight to a member that keeps it, of a local whose destructor can give it out.
struct CSets { CDFn m_i; template <typename t_F> void f_Set(KEEPS t_F const &_f) { m_i = CDFn(_f); } }; struct CGivesSet { CSets m_S; ~CGivesSet(); }; struct CHoldsSet { CSets m_S; };
struct COwnSet { CDFn m_i; ~COwnSet(); template <typename t_F> void f_Set(KEEPS t_F const &_f) { m_i = CDFn(_f); } };
void q1() { CLock L; CGivesSet B; B.m_S.f_Set([&] { L.f_Use(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q2() { CLock L; CHoldsSet B; B.m_S.f_Set([&] { L.f_Use(); }); } // W known false until 7.2.1g (R248): no written destructor
// CHECK-MESSAGES: :[[@LINE-1]]:48: warning: 'L' ends with its scope, but a view of it (its address, a re{{.*}}
void q3() { CLock L; COwnSet B; B.f_Set([&] { L.f_Use(); }); } // C its own function's declaration answers for it
