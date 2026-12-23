// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// A closure held by a dropped result only: clear where the parameter declares nothing else, nothing beside can take it, and no member function is called on the result (R180 (d)).
#define A(x) [[clang::annotate(x)]]
struct CStr { char *m_p; CStr(CStr const &); CStr(); ~CStr(); };
CStr fg_Str(int _x); extern bool g_b; inline int g_n;
struct CAny { void *m_p; CAny(); template <typename T> CAny(A("malterlib-keeps-argument") T const &_t) { m_p = new T(_t); } CAny(CAny const &); CAny &operator = (CAny const &); ~CAny(); }; inline CAny g_a;
template <typename T> void fg_KeepT(A("malterlib-keeps-argument") T const &_t) { g_a = CAny(_t); }
template <typename T> void fg_UndT(T const &_t) { (void)sizeof(_t); }
template <typename F> struct TCExpr2 { F m_f; TCExpr2(F _f) : m_f(_f) {} auto f_Eval() const { return m_f(); } void f_Reg() const { g_a = CAny(*this); } A("malterlib-returns-part") TCExpr2 const &f_Me() const { return *this; } int f_N() const { return 1; } };
template <typename F> TCExpr2<F> fg_E2(A("malterlib-returns-part") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:83: warning: 'fg_E2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not b{{.*}}
template <typename F> TCExpr2<F> fg_EKC2(A("malterlib-returns-part") A("malterlib-keeps-copy-of-argument") F _f) { g_a = CAny(_f); return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'fg_EKC2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not{{.*}}
template <typename F> TCExpr2<F> fg_EK2(A("malterlib-returns-part") A("malterlib-keeps-argument") F _f) { g_a = CAny(_f); return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:130: warning: 'fg_EK2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F> struct TCExpr7 { F m_f; TCExpr7(A("malterlib-keeps-argument") F _f) : m_f(_f) {} auto f_Eval() const { return m_f(); } void f_Reg() const { g_a = CAny(*this); } A("malterlib-returns-part") TCExpr7 const &f_Me() const { return *this; } int f_N() const { return 1; } };
template <typename F> TCExpr7<F> fg_E7(A("malterlib-returns-part") F _f) { return TCExpr7<F>(_f); }
template <typename F> TCExpr7<F> fg_EKC7(A("malterlib-returns-part") A("malterlib-keeps-copy-of-argument") F _f) { g_a = CAny(_f); return TCExpr7<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'fg_EKC7' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not{{.*}}
template <typename F> TCExpr7<F> fg_EK7(A("malterlib-returns-part") A("malterlib-keeps-argument") F _f) { g_a = CAny(_f); return TCExpr7<F>(_f); }
void n01() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_E2([&]() { return fStr(_x); }); }; fNested(1); } // C 2 discarded
void n02() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { fg_E2([&]() { return fStr(_x); }); }; fNested(1); } // C 2 discarded, no cast
void n03() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_E2([&]() { return fStr(_x); }).f_Eval(); }; fNested(1); } // W 2 a member function that is not declared
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void n08() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { static auto s_e = fg_E2([&]() { return fStr(_x); }); (void)s_e; }; fNested(1); } // W 2 a static
// CHECK-MESSAGES: :[[@LINE-1]]:146: warning: 'Value' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgume{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:146: warning: '_x' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument,{{.*}}
void n10() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { g_a = CAny(fg_E2([&]() { return fStr(_x); })); }; fNested(1); } // W 2 a global
// CHECK-MESSAGES: :[[@LINE-1]]:139: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void n13() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { fg_KeepT(fg_E2([&]() { return fStr(_x); }).f_Me()); }; fNested(1); } // W 2 itself, by a member function
// CHECK-MESSAGES: :[[@LINE-1]]:131: warning: 'Value' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgume{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:131: warning: '_x' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument,{{.*}}
// CHECK-MESSAGES: :[[@LINE-3]]:137: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void n14() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { fg_E2([&]() { return fStr(_x); }).f_Reg(); }; fNested(1); } // W? 2 registers itself, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void n17() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_EKC2([&]() { return fStr(_x); }); }; fNested(1); } // W 2 a copy is kept beside
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void n18() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_EK2([&]() { return fStr(_x); }); }; fNested(1); } // W 2 it is kept beside
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void n19() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { throw fg_E2([&]() { return fStr(_x); }); }; fNested(1); } // W 2 thrown
// CHECK-MESSAGES: :[[@LINE-1]]:134: warning: 'Value' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgume{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:134: warning: '_x' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument,{{.*}}
void n25() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_E7([&]() { return fStr(_x); }); }; fNested(1); } // C 7 discarded
void n26() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { fg_E7([&]() { return fStr(_x); }); }; fNested(1); } // C 7 discarded, no cast
void n38() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { fg_E7([&]() { return fStr(_x); }).f_Reg(); }; fNested(1); } // W? 7 registers itself, undeclared
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void n41() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_EKC7([&]() { return fStr(_x); }); }; fNested(1); } // W 7 a copy is kept beside
// CHECK-MESSAGES: :[[@LINE-1]]:136: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
template <typename F> TCExpr2<F> fg_D0v(A("malterlib-returns-part") A("malterlib-keeps-copy-of-argument") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:122: warning: 'fg_D0v' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F> TCExpr2<F> fg_D1v(A("malterlib-returns-part") A("malterlib-keeps-given-function") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:120: warning: 'fg_D1v' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F> TCExpr2<F> fg_D2v(A("malterlib-returns-part") A("malterlib-runs-given-function-before-completion") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'fg_D2v' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F> TCExpr2<F> fg_D3v(A("malterlib-returns-part") A("malterlib-runs-given-function") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:119: warning: 'fg_D3v' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F> TCExpr2<F> fg_D4v(A("malterlib-returns-part") A("malterlib-result-holds-copy-of-argument") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:129: warning: 'fg_D4v' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F> TCExpr2<F> fg_D5v(A("malterlib-returns-part") A("malterlib-keeps-argument-beyond-object") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'fg_D5v' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F> TCExpr2<F> fg_D6v(A("malterlib-returns-part") A("malterlib-runs-given-function-in-place") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:128: warning: 'fg_D6v' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F> TCExpr2<F> fg_D7v(A("malterlib-returns-part") A("malterlib-runs-at-scope-end") F _f) { return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:117: warning: 'fg_D7v' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not {{.*}}
template <typename F, typename T> TCExpr2<F> fg_T1(A("malterlib-returns-part") F _f, A("malterlib-keeps-argument") T &_t) { _t = CAny(_f); return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:147: warning: 'fg_T1' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not b{{.*}}
template <typename F> TCExpr2<F> fg_T2(A("malterlib-returns-part") F _f, CAny &_t) { _t = CAny(_f); return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:108: warning: 'fg_T2' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not b{{.*}}
template <typename F, typename G> TCExpr2<F> fg_T3(A("malterlib-returns-part") F _f, G const &_g) { _g(_f); return TCExpr2<F>(_f); }
// CHECK-MESSAGES: :[[@LINE-1]]:116: warning: 'fg_T3' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not b{{.*}}
void d0v() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_D0v([&]() { return fStr(_x); }); }; fNested(1); } // W returns-part and eeps-copy-of-argument F _f
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void d1v() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_D1v([&]() { return fStr(_x); }); }; fNested(1); } // W returns-part and eeps-given-function F _f
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void d2v() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_D2v([&]() { return fStr(_x); }); }; fNested(1); } // W returns-part and uns-given-function-before-completion F _f
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void d3v() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_D3v([&]() { return fStr(_x); }); }; fNested(1); } // W returns-part and uns-given-function F _f
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void d4v() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_D4v([&]() { return fStr(_x); }); }; fNested(1); } // W returns-part and esult-holds-copy-of-argument F _f
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void d5v() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_D5v([&]() { return fStr(_x); }); }; fNested(1); } // W returns-part and eeps-argument-beyond-object F _f
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void d6v() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_D6v([&]() { return fStr(_x); }); }; fNested(1); } // C returns-part and uns-given-function-in-place F _f
void d7v() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_D7v([&]() { return fStr(_x); }); }; fNested(1); } // W returns-part and uns-at-scope-end F _f
// CHECK-MESSAGES: :[[@LINE-1]]:135: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void fg_T1_() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_T1([&]() { return fStr(_x); }, g_a); }; fNested(1); } // W fg_T1 given, g_a
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void fg_T2_() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_T2([&]() { return fStr(_x); }, g_a); }; fNested(1); } // W fg_T2 given, g_a
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
void fg_T3_() { int Value = 3; auto fStr = [&](int _x) -> CStr { return fg_Str(_x + Value); }; auto fNested = [&](int _x) { (void)fg_T3([&]() { return fStr(_x); }, [](auto const &_c) { g_a = CAny(_c); }); }; fNested(1); } // W fg_T3 given, [](auto const &_c) { g_a = CAny(_c); }
// CHECK-MESSAGES: :[[@LINE-1]]:137: warning: 'fStr' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgumen{{.*}}
