// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 344, static-storage finding 2: a local class answers for the
// template arguments of the variable template its lambda is written in (the
// lambda's context declaration); a class local to a lambda an alias template
// is instantiated with, whose arguments can't be told, is refused by the
// type walks (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
template <typename T> inline auto g_fMake = []
{
	struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; };
	return CStorage{};
};
template <typename T> using TStorage = decltype([] { struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; }; return CStorage{}; }());
using TPlainStorage = decltype([] { struct CStorage { int m_Value; }; return CStorage{}; }());
struct CVariable { decltype(g_fMake<int const *>()) m_Storage; };
struct CVariablePlain { decltype(g_fMake<int>()) m_Storage; };
struct CAlias { TStorage<int const *> m_Storage; };
struct CAliasPlain { TStorage<int> m_Storage; };
struct CPlain { TPlainStorage m_Storage; };
TCFuture<int> fg_Variable(DMibStaticStorage CVariable const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: TCFuture coroutine 'fg_Variable' uses '_p' after a suspension, but it takes it as 'const C{{.*}}
TCFuture<int> fg_VariablePlain(DMibStaticStorage CVariablePlain const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // W (round 345): a class defined inside a lambda's body is refused
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: TCFuture coroutine 'fg_VariablePlain' uses '_p' after a suspension,{{.*}}
TCFuture<int> fg_Alias(DMibStaticStorage CAlias const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // W (not reported by 2d6580b4a66a)
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: TCFuture coroutine 'fg_Alias' uses '_p' after a suspension, but it takes it as 'const CAli{{.*}}
TCFuture<int> fg_AliasPlain(DMibStaticStorage CAliasPlain const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Bytes[0]; } // W (not reported by 2d6580b4a66a) refused: its arguments can't be told
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: TCFuture coroutine 'fg_AliasPlain' uses '_p' after a suspension, but it takes it as 'const{{.*}}
TCFuture<int> fg_Plain(DMibStaticStorage CPlain const *_p) { co_await fg_Wait(); co_return _p->m_Storage.m_Value; } // W (round 345): a class defined inside a lambda's body is refused
// CHECK-MESSAGES: :[[@LINE-1]]:56: warning: TCFuture coroutine 'fg_Plain' uses '_p' after a suspension,{{.*}}
