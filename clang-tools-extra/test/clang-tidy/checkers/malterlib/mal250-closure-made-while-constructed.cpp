// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -fblocks -I %S/Inputs

// A closure made while its object is made (in a constructor's member initializer, before the members declared after it
// have their value) hands out the object. A generic lambda no call instantiated has no code that runs, and a coroutine
// closure awaited where it is made is a part of the body it is written in: both are clean. A closure that leaves and reads a
// member before its value is reported (Assignment 91 item 4). A block capturing `this` in a member initializer refuses the
// constructor, and a closure written in it is judged by its declarations as a closure that leaves is. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
using namespace NMib::NConcurrency;
inline constexpr int gc_X = 1;
void fg_Need(DMibStaticStorage int const *_p);
void fg_Call(TCFunction<void ()> &&_f);
template <typename t_CType> DMibStaticStorage int const *fg_SOf(t_CType const &_Object);
struct CLate
{
	DMibStaticStorage int const *m_pEarly = &gc_X;
	int m_i;
	DMibStaticStorage int const *m_pLate = &gc_X;
	CLate(int) : m_i(({
		fg_Call([&] { fg_Need(m_pLate); }); // W: reads a member before its value
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: 'm_pLate' is declared to point to what has static storage duration (DMibStaticStorage), but is read here before it is given its value, so it holds an indeterminate pointer; give it its value before it is used
		0; }))
	{
	}
};
struct CNever
{
	DMibStaticStorage int const *m_pEarly = &gc_X;
	int m_i;
	DMibStaticStorage int const *m_pLate = &gc_X;
	CNever(int) : m_i(({
		auto fNever = [&](auto) { fg_Need(m_pLate); };
		(void)fNever;
		0; }))
	{
	}
};
TCFuture<int> fg_Awaited()
{
	DMibStaticStorage int const *pStatic = &gc_X;
	int const *pCopy = pStatic;
	co_await [pCopy]() -> TCFuture<int> { fg_Need(pCopy); co_return 0; }(); // C: a copy made of what is static, in a closure awaited where it is made
	co_return 0;
}
struct CBlock
{
	DMibStaticStorage int const *m_pEarly = &gc_X;
	int m_i;
	DMibStaticStorage int const *m_p = &gc_X;
	CBlock(int) : m_i(({
		^{
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'CBlock' is not analysed by the malterlib checks because it uses a block capturing this while the object is made; nothing in it is verified or credited (DMibStaticStorage)
			int const *ct = fg_SOf(*this);
			auto lt = [ct] { fg_Need(ct); }; // W: judged by its declarations, the constructor is refused
// CHECK-MESSAGES: :[[@LINE-1]]:29: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but what is given to it here may not; give it only what a variable of static storage duration is, or null
			lt();
		}();
		0; }))
	{
	}
};
