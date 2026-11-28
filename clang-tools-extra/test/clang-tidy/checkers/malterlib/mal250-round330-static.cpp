// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs -fblocks

// Round 330, static-storage finding 2: the plain values of the deep-static
// walk are a closed list; a block pointer refuses (lines marked // W must
// warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CBlock { void (^m_fBlock)(); int m_Value = 0; };
struct CPlain { _Complex double m_Complex; int m_aValues[2] = {}; decltype(nullptr) m_Null; };
TCFuture<int> fg_Block(DMibStaticStorage CBlock const *_pBlock) // W (not reported by c921b064707b)
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: TCFuture coroutine 'fg_Block' uses '_pBlock' after a s{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:56: note: {{.*}}'m_fBlock' of 'CBlock' is a kind of value that can refer
{
	co_await fg_Wait();
	co_return _pBlock->m_Value;
}
TCFuture<int> fg_Plain(DMibStaticStorage CPlain const *_pPlain) // C
{
	co_await fg_Wait();
	co_return _pPlain->m_aValues[0];
}
