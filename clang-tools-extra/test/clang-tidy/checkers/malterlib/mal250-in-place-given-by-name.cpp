// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A closure KEPT IN A LOCAL and given BY NAME to a parameter declared DMibRunsGivenFunctionInPlace (or to-completion, or one
// of InPlaceCallees) is in place when every use of the local is a call, such a giving, or a capture by another closure
// that is itself in place: one use that keeps or returns it makes it leave. The ONE notion (calledOnlyInPlace) of the
// local-lifetime rule, actor-phase and coroutine-lambda-call. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
#include "malterlib-runs-in-place.h"
struct CProperties
{
	int const *f_Get() const { return &m_Value; }
// CHECK-MESSAGES: :[[@LINE-1]]:36: warning: 'f_Get' is const, by which callers trust{{.*}}it, or a part of it, is returned here{{.*}}
	int m_Value = 0;
};
template <bool tf_bX, typename tf_FFill>
void fg_CallFull(DMibRunsGivenFunctionInPlace tf_FFill &&_fFill, CProperties const &_Properties)
{
	_fFill.template operator ()<tf_bX>(_Properties);
}
template <typename tf_FFill>
void fg_CallFill(DMibRunsGivenFunctionInPlace tf_FFill &&_fFill, CProperties const &_Properties)
{
	if (_Properties.m_Value)
		fg_CallFull<true>(_fFill, _Properties);
	else
		fg_CallFull<false>(_fFill, _Properties);
}
template <typename tf_FFill>
void fg_CallPlain(DMibRunsGivenFunctionInPlace tf_FFill &&_fFill, CProperties const &_Properties) { _fFill(_Properties); }
template <typename tf_FFill>
void fg_Keep(tf_FFill &&_fFill, CProperties const &_Properties) { (void)sizeof(_fFill); }
int fg_Gradient(CProperties const &_Start)
{
	CProperties PropertiesStart = _Start;
	int Sum = 0;
	auto fFill = [&]<bool tf_bX>(CProperties const &_Properties) // C: given by name to an in-place parameter, only that
		{
			int const *pStart = PropertiesStart.f_Get();
			Sum += *pStart + (tf_bX ? _Properties.m_Value : 0);
		}
	;
	fg_CallFill(fFill, PropertiesStart);
	return Sum;
}
int fg_Plain(CProperties const &_Start)
{
	CProperties PropertiesStart = _Start;
	int Sum = 0;
	auto fFill = [&](CProperties const &_Properties) // C: an ordinary lambda, called too
		{
			Sum += *PropertiesStart.f_Get() + _Properties.m_Value;
		}
	;
	fFill(PropertiesStart);
	fg_CallPlain(fFill, PropertiesStart);
	return Sum;
}
int fg_Kept(CProperties const &_Start)
{
	CProperties PropertiesStart = _Start;
	auto fFill = [&](CProperties const &_Properties) { (void)PropertiesStart.f_Get(); (void)_Properties; }; // W: also given to a parameter that keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'PropertiesStart' ends with its scope, but a view of it{{.*}}
	fg_Keep(fFill, PropertiesStart);
	fg_CallPlain(fFill, PropertiesStart);
	return 0;
}
inline void *g_pKept;
int fg_Stored(CProperties const &_Start)
{
	CProperties PropertiesStart = _Start;
	auto fFill = [&](CProperties const &_Properties) { (void)PropertiesStart.f_Get(); (void)_Properties; }; // W: its address is kept
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: 'PropertiesStart' ends with its scope, but a view of it{{.*}}
	g_pKept = &fFill; // CHECK-MESSAGES: :[[@LINE]]:12: warning: 'fFill' ends with its scope, but a view of it{{.*}}
//
	fg_CallPlain(fFill, PropertiesStart);
	return 0;
}
