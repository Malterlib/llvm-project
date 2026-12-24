// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// Of several locals that hold a closure the one declared first is named, whatever order the analysis meets them in: the names
// are kept by their addresses, and the same file named another of them from run to run. Several functions, for a binary that
// takes the order of the addresses to have little chance of naming the first of each.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CObj { int m_n = 0; };
using FF = NMib::NFunction::TCFunction<void ()>;

void fg_Three0()
{
	FF fFirst;
	FF fSecond;
	FF fThird;
	{
		CObj Object;
		auto fLocal = [&]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'Object' ends with its scope, but what refers to it is kept here in 'fFirst', {{.*}}
			{
				++Object.m_n;
			}
		;
		fThird = fLocal;
		fSecond = fThird;
		fFirst = fSecond;
	}
	fFirst();
}

void fg_Three1()
{
	FF fFirst;
	FF fSecond;
	FF fThird;
	{
		CObj Object;
		auto fLocal = [&]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'Object' ends with its scope, but what refers to it is kept here in 'fFirst', {{.*}}
			{
				++Object.m_n;
			}
		;
		fThird = fLocal;
		fSecond = fThird;
		fFirst = fSecond;
	}
	fFirst();
}

void fg_Three2()
{
	FF fFirst;
	FF fSecond;
	FF fThird;
	{
		CObj Object;
		auto fLocal = [&]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'Object' ends with its scope, but what refers to it is kept here in 'fFirst', {{.*}}
			{
				++Object.m_n;
			}
		;
		fThird = fLocal;
		fSecond = fThird;
		fFirst = fSecond;
	}
	fFirst();
}

void fg_Three3()
{
	FF fFirst;
	FF fSecond;
	FF fThird;
	{
		CObj Object;
		auto fLocal = [&]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'Object' ends with its scope, but what refers to it is kept here in 'fFirst', {{.*}}
			{
				++Object.m_n;
			}
		;
		fThird = fLocal;
		fSecond = fThird;
		fFirst = fSecond;
	}
	fFirst();
}

void fg_Three4()
{
	FF fFirst;
	FF fSecond;
	FF fThird;
	{
		CObj Object;
		auto fLocal = [&]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'Object' ends with its scope, but what refers to it is kept here in 'fFirst', {{.*}}
			{
				++Object.m_n;
			}
		;
		fThird = fLocal;
		fSecond = fThird;
		fFirst = fSecond;
	}
	fFirst();
}

void fg_Three5()
{
	FF fFirst;
	FF fSecond;
	FF fThird;
	{
		CObj Object;
		auto fLocal = [&]
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: 'Object' ends with its scope, but what refers to it is kept here in 'fFirst', {{.*}}
			{
				++Object.m_n;
			}
		;
		fThird = fLocal;
		fSecond = fThird;
		fFirst = fSecond;
	}
	fFirst();
}
