// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// An object made from a closure, inside another closure, used up by the full expression it is in, whatever is called on it (R269).
// The test macros' comparison cut down, no headers: an expression object made from a closure is compared, inside a closure that captured what it uses.
#define A(x) [[clang::annotate(x)]]
#define PART A("malterlib-returns-part")
#define KEEP A("malterlib-keeps-argument")
struct CStr { char *m_p; CStr(CStr const &); CStr(); ~CStr(); }; struct CObj { int m_i; CStr f_Str(int _x) const; };
template <typename L, typename R> struct TCBoth { L const &m_L; R const &m_R; TCBoth(KEEP L const &_L, KEEP R const &_R) : m_L(_L), m_R(_R) {} bool f_Get() const; };
template <typename F> struct TCEx {
	F m_f; TCEx(KEEP F _f) : m_f(_f) {} bool f_Get() const;
	template <typename G> PART TCBoth<TCEx, TCEx<G>> operator == (PART TCEx<G> const &_o) const { return TCBoth<TCEx, TCEx<G>>(*this, _o); }
	template <typename G> PART TCBoth<TCEx, TCEx<G>> f_Eq(PART TCEx<G> const &_o) const { return TCBoth<TCEx, TCEx<G>>(*this, _o); }
	bool operator < (int _i) const; A("malterlib-not-given-back") bool operator > (int _i) const; };
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: 'operator>' is declared with an annotation ('malterlib-not-given-back') on a declaration kind it isn't for: it{{.*}}
template <typename F> TCEx<F> fg_Ex(PART F _f) { return TCEx<F>(_f); }
template <typename F, typename G> TCBoth<TCEx<F>, TCEx<G>> fg_Eq(PART TCEx<F> const &_a, PART TCEx<G> const &_b) { return TCBoth<TCEx<F>, TCEx<G>>(_a, _b); }
struct CNo { CStr m_s; }; extern TCEx<CNo> const g_No; extern bool g_b; void fg_T(bool);
template <typename T> void fg_Use(T const &_t); template <typename T> void fg_InPlace(A("malterlib-runs-given-function-in-place") T &&_t) { _t(); }
void fg_Direct() { CObj O; (void)(fg_Ex([&] { return O.f_Str(1); }) == g_No); } // C 1: no outer closure
void fg_A() { CObj O; auto f = [&] { (void)(fg_Ex([&] { return O.f_Str(1); }) == g_No); }; f(); } // C 2: in a closure, compared (the macro)
void fg_B() { CObj O; auto f = [&] { (void)fg_Ex([&] { return O.f_Str(1); }); }; f(); } // C 3: in a closure, the expression alone
void fg_C() { CObj O; auto f = [&] { (void)fg_Ex([&] { return O.f_Str(1); }).f_Eq(g_No); }; f(); } // C 4: by a named member function
void fg_D() { CObj O; auto f = [&] { (void)fg_Eq(fg_Ex([&] { return O.f_Str(1); }), g_No); }; f(); } // C 5: by a free function
void fg_E() { CObj O; auto f = [&] { g_b = (fg_Ex([&] { return O.f_Str(1); }) == g_No).f_Get(); }; f(); } // C 6: read at once
void fg_F() { CObj O; auto f = [&] { g_b = fg_Ex([&] { return O.f_Str(1); }) < 1; }; f(); } // C 7: an undeclared operator that gives a bool
void fg_G() { CObj O; auto f = [&] { g_b = fg_Ex([&] { return O.f_Str(1); }) > 1; }; f(); } // C 8: the same, the operator declared DMibNotGivenBack
void fg_H() { CObj O; auto f = [&] { g_b = fg_Ex([&] { return O.f_Str(1); }).f_Get(); }; f(); } // C 9: an undeclared member function
void fg_I() { CObj O; auto f = [&] { auto e = fg_Ex([&] { return O.f_Str(1); }); (void)(e == g_No); }; f(); } // C 10: the expression in a local first
void fg_J() { CObj O; [&] { (void)(fg_Ex([&] { return O.f_Str(1); }) == g_No); }(); } // C 11: the outer closure called on the spot
void fg_K() { CObj O; fg_InPlace([&] { (void)(fg_Ex([&] { return O.f_Str(1); }) == g_No); }); } // C 12: the outer closure run in place
void fg_L() { CObj O; auto f = [&] { CStr s = O.f_Str(1); (void)(fg_Ex([&] { return s; }) == g_No); }; f(); } // C 13: the closure's own local
// The test macros with the declarations of their headers (Malterlib_Test.h, Malterlib_Test_Private.h, Malterlib_Test_Expression.h).
using ch8 = char; using int32 = int; enum ETest { ETest_FailAndStop }; enum ELambda { ELambda_None, ELambda_NoEval }; enum EOperator { EOperator_Equal };
template <typename t_CLeft, typename t_CRight, EOperator t_Operator> struct TCExpressionWithOperator
{
	const t_CLeft &m_Left; const t_CRight &m_Right;
	TCExpressionWithOperator(KEEP const t_CLeft &_Left, KEEP const t_CRight &_Right) : m_Left(_Left), m_Right(_Right) {}
	bool f_Eval(CStr *o_pValueDesc) const;
};
template <typename t_CType, ELambda t_Lambda, typename t_CLambdaReturn = void> struct TCExpression
{
	TCExpression(KEEP t_CType _Lambda, KEEP ch8 const *_pDescription) : mp_Lambda(_Lambda), mp_pDescription(_pDescription) {}
	bool f_Eval(CStr *o_pValueDesc) const;
	template <typename tf_CType, ELambda tf_Lambda, typename tf_CLambdaReturn>
	PART auto operator == (PART TCExpression<tf_CType, tf_Lambda, tf_CLambdaReturn> const &_Other) const
		-> TCExpressionWithOperator<TCExpression, TCExpression<tf_CType, tf_Lambda, tf_CLambdaReturn>, EOperator_Equal>
	{ return TCExpressionWithOperator<TCExpression, TCExpression<tf_CType, tf_Lambda, tf_CLambdaReturn>, EOperator_Equal>(*this, _Other); }
private:
	t_CType mp_Lambda; ch8 const *mp_pDescription;
};
template <typename tf_CType> auto fg_GetExpression(PART tf_CType &&_Type, PART ch8 const *_pDescription) -> TCExpression<tf_CType, ELambda_None> { return TCExpression<tf_CType, ELambda_None>(_Type, _pDescription); }
template <typename tf_CType> auto fg_GetLambdaExpressionNoEval(PART tf_CType _Type, PART ch8 const *_pDescription) -> TCExpression<tf_CType, ELambda_NoEval, decltype(_Type())>
{ return TCExpression<tf_CType, ELambda_NoEval, decltype(_Type())>(_Type, _pDescription); }
struct CDummyExpression {};
template <bool t_bFailureOnly, typename t_CExpression = CDummyExpression> struct TCTestFunctionHelper
{
	t_CExpression m_Expression;
	TCTestFunctionHelper(A("malterlib-static-storage") ch8 const *_pFile, int32 _Line, t_CExpression &&_Expression);
	TCTestFunctionHelper(TCTestFunctionHelper &&_Right);
	template <bool tf_bFailureOnly, typename tf_CExpression> TCTestFunctionHelper(TCTestFunctionHelper<tf_bFailureOnly, tf_CExpression> &&_Right, t_CExpression const &_NewExpression) : m_Expression(_NewExpression) {}
	~TCTestFunctionHelper();
	operator bool () const;
	TCTestFunctionHelper &operator () (ETest _FailureAction);
	TCTestFunctionHelper &operator () (ch8 const *_pMessage);
	template <typename tf_CExpression> TCTestFunctionHelper<t_bFailureOnly, tf_CExpression> operator () (tf_CExpression const &_Expression) { return TCTestFunctionHelper<t_bFailureOnly, tf_CExpression>(static_cast<TCTestFunctionHelper &&>(*this), _Expression); }
	TCTestFunctionHelper<t_bFailureOnly, bool> operator () (bool _bExpression);
};
struct CThrows { CStr m_s; }; CThrows fg_ThrowsException(int _i); struct CCategory { CCategory(ch8 const *); template <typename F> void operator % (A("malterlib-runs-given-function-in-place") F const &_f) { _f(); } };
#define DMibTest false ? false : TCTestFunctionHelper<false>("file", 1, CDummyExpression())
#define DMibExpectException(d_Expression, ...) DMibTest(fg_GetLambdaExpressionNoEval([&]() { return d_Expression; }, #d_Expression) == fg_GetExpression(fg_ThrowsException(__VA_ARGS__), "e"))
void m1() { CObj O; DMibExpectException(O.f_Str(1), 1); } // C no closure around
void m2() { CObj O; CCategory("a") % [&] () { DMibExpectException(O.f_Str(1), 1); }; } // C in a category, as in the tests
void m3() { CCategory("a") % [&] () { CObj O; CCategory("b") % [&] () { DMibExpectException(O.f_Str(1), 1); DMibExpectException(O.f_Str(2), 1); }; }; } // C in one within another
void m4() { CObj O; auto f = [&] (int _i) { DMibExpectException(O.f_Str(_i), 1); }; f(1); } // C in a named closure
void m5() { CObj O; CCategory("a") % [&] () { DMibExpectException(O.f_Str(1), 1)(ETest_FailAndStop)("message"); }; } // C with an action and a message
void m6() { CObj O; auto fMake = [&] (int _i) { return O.f_Str(_i); }; CCategory("a") % [&] () { DMibExpectException(fMake(1), 1); }; } // C through a closure
template <typename T> struct TCHold { T const *m_p; TCHold(KEEP T const &_t) : m_p(&_t) {} }; template <typename T> TCHold(T const &) -> TCHold<T>; inline void const *g_p;
void m7() { CObj O; CCategory("a") % [&] () { static auto s_H = fg_GetLambdaExpressionNoEval([&]() { return O.f_Str(1); }, "a"); (void)s_H; }; } // W kept in a static
// CHECK-MESSAGES: :[[@LINE-1]]:94: warning: 'O' ends with its scope, but what is kept here refers to it (given to a parameter declared DMibKeepsArgument, {{.*}}
