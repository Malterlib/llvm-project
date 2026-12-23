// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase,malterlib-coroutine-lambda-call %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Statements in a closure in place get the verdict of the same statement written directly (..d): the closure's body is lowered into
// the maker where it runs. W: reported, C: clean.
#define KEEPS [[clang::annotate("malterlib-keeps-argument")]]
#define PART [[clang::annotate("malterlib-returns-part", "")]]
#define INPLACE [[clang::annotate("malterlib-runs-given-function-in-place")]]
struct CObj { CObj(); ~CObj(); int f_Get() const; int m_i; };

// (A) the result of a call that holds its argument is a local or a temporary of a closure in place; the closure in it captures a local of the function
template <typename t_F> struct TCHold { t_F m_f; TCHold(KEEPS t_F const &_f) : m_f(_f) {} ~TCHold() {} bool operator == (int _i) const; };
template <typename t_F> TCHold<t_F> fg_Hold(PART t_F const &_f) { return TCHold<t_F>(_f); }
void a1() { CObj Root; auto fT = [&] { auto H = fg_Hold([&] { (void)Root.f_Get(); }); }; fT(); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:57: warning: 'Root' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it){{.*}}
void a1d() { CObj Root; { auto H = fg_Hold([&] { (void)Root.f_Get(); }); } } // C
void a1i() { CObj Root; [&] { auto H = fg_Hold([&] { (void)Root.f_Get(); }); }(); } // C
void a2() { CObj Root; auto fT = [&] { (void)(fg_Hold([&] { (void)Root.f_Get(); }) == 1); }; fT(); } // W: a member function that is not declared is called on what holds it
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: {{.*}}
void a3() { CObj Root; auto fT = [&] { TCHold H([&] { (void)Root.f_Get(); }); }; fT(); } // C
void a4() { CObj Root; auto fT = [&] { static auto s_H = fg_Hold([&] { (void)Root.f_Get(); }); }; fT(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: 'Root' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}

// (B) the value of a pointer (not the variable) used in a closure in place
struct CCtx; struct CSess; CSess *fg_New(CCtx *_p);
template <typename tf_F> void fg_Run(INPLACE tf_F &&_f) { _f(); }
struct CKeep { char const *m_s; void f_Set(KEEPS char const *_p) { m_s = _p; } };
struct CB { CSess *m_p; 
	void b1(CCtx *_pC) { fg_Run([&] { m_p = fg_New(_pC); }); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: '_pC' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (st{{.*}}
	void b2(CCtx *_pC) { auto f = [&] { m_p = fg_New(_pC); }; f(); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:44: warning: '_pC' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (st{{.*}}
	void b2d(CCtx *_pC) { m_p = fg_New(_pC); } // C
};
void b3(KEEPS char const *_p, CKeep &_K) { auto &p = _p; auto f = [&] { _K.f_Set(p); }; f(); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: '_p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); {{.*}}
void b3d(KEEPS char const *_p, CKeep &_K) { auto &p = _p; _K.f_Set(p); } // C
void b4(KEEPS char const *_p, CKeep &_K) { auto f = [&] { _K.f_Set(_p); }; f(); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:68: warning: '_p' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, or an object that keeps it); {{.*}}

// (C) a pointer to an element, through references that are locals of the closure
struct CElem { CElem *m_pParent; };
struct CMap { CMap(); ~CMap(); PART CElem &operator [] (int _i); CElem **m_p; };
struct CPtrMap { CPtrMap(); ~CPtrMap();  PART CElem **f_Find(int _i); CElem **m_p; };
void c1() { CMap Rules; CMap Builds; auto fT = [&] { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fT(); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:109: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here ({{.*}}
void c1d() { CMap Rules; CMap Builds; auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; } // C
void c1w() { CMap Builds; CMap Rules; auto fT = [&] { auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; }; fT(); } // C as c1wd: the end of a container of elements without a destructor reads nothing (7.5.4a)
// CHECK-MESSAGES: :[[@LINE-1]]:110: warning: 'Rules' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here ({{.*}}
void c2() { CMap Out; CPtrMap Mapping; auto fT = [](CMap &o_G, CPtrMap &o_M) { auto &O = o_G[1]; auto p = o_M.f_Find(1); if (p) O.m_pParent = *p; }; fT(Out, Mapping); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:143: warning: 'Mapping' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here{{.*}}
void c2d() { CMap Out; CPtrMap Mapping; auto &O = Out[1]; auto p = Mapping.f_Find(1); if (p) O.m_pParent = *p; } // C
void c3(CMap *_pW) { auto &W = *_pW; auto fT = [&] { CElem *pP = nullptr; for (int i = 0; i < 3; ++i) { auto &G = W[i]; G.m_pParent = pP; pP = &G; } }; fT(); } // C
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: '_pW' ends with its scope, but a view of it (its address, a reference to it or to a part of it, a closure that captures it) is kept here (st{{.*}}
void c3d(CMap *_pW) { auto &W = *_pW; CElem *pP = nullptr; for (int i = 0; i < 3; ++i) { auto &G = W[i]; G.m_pParent = pP; pP = &G; } } // C

// (D) the result of a closure that gives back a part of one parameter is taken for a view of the other argument too
struct CStrV { CStrV(); ~CStrV(); PART char const *f_GetStr() const; char *m_p; };
void d1() { auto f = [&](char const *_n, CStrV &o_v) -> char const * { return o_v.f_GetStr(); }; CStrV V; char const *p = nullptr; { CStrV N; p = f(N.f_GetStr(), V); } (void)*p; } // C
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'N' ends with its scope, but what refers to it is kept here in 'p', which is declared in a scope enclosing 'N''s and can be read after 'N' e{{.*}}
char const *fg_Give(char const *_n, PART CStrV &o_v);
void d1d() { CStrV V; char const *p = nullptr; { CStrV N; p = fg_Give(N.f_GetStr(), V); } (void)*p; } // C
// r1: direct forms of the two W programs
void a4d() { CObj Root; static auto s_H = fg_Hold([&] { (void)Root.f_Get(); }); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: 'Root' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void c1wd() { CMap Builds; CMap Rules; auto &R = Rules[0]; auto &B = Builds[0]; B.m_pParent = &R; } // C
