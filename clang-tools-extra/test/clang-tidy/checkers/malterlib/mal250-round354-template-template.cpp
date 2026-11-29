// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 354, static-storage finding 2: a class given a template TEMPLATE
// argument (or an expansion of one) is never plain data, never deeply
// static, never unable to refer or to hold a callable: templateTypeArguments
// can't tell its arguments and every user fails closed. Classes of plain
// type arguments are judged as before (lines marked // W must warn, // C must
// stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
template <class T> struct TCPlain { T m_Value; };
template <template <class> class t_TCStored> struct TCBox
{
	alignas(t_TCStored<int const *>) unsigned char m_Bytes[sizeof(t_TCStored<int const *>)];
	t_TCStored<int const *> const &f_Get() const { return *reinterpret_cast<t_TCStored<int const *> const *>(m_Bytes); }
};
template <class T> struct TCTypeBox
{
	alignas(T) unsigned char m_Bytes[sizeof(T)];
	T const &f_Get() const { return *reinterpret_cast<T const *>(m_Bytes); }
};
template <template <class> class... t_TCStored> struct TCPackBox { unsigned char m_Bytes[16]; };
struct CDesc { TCBox<TCPlain> m_Box; };
struct CDescType { TCTypeBox<TCPlain<int const *>> m_Box; };
struct CDescPack { TCPackBox<TCPlain, TCPlain> m_Box; };
struct CDescPlain { TCTypeBox<TCPlain<int>> m_Box; };
struct ICVirtual { virtual TCBox<TCPlain> f_Get() const = 0; int m_X = 0; };
struct ICVirtualType { virtual TCTypeBox<TCPlain<int const *>> f_Get() const = 0; int m_X = 0; };
struct ICVirtualPlain { virtual TCTypeBox<TCPlain<int>> f_Get() const = 0; int m_X = 0; };
TCFuture<int> fg_T(DMibStaticStorage CDesc const *_p) { co_await fg_Wait(); co_return *_p->m_Box.f_Get().m_Value; } // W (not reported by 26f5f16ff3ef): a template template argument
// CHECK-MESSAGES: :[[@LINE-1]]:51: warning: TCFuture coroutine 'fg_T' uses '_p' after a suspension, but it takes it as 'const CDesc *', which refers to da{{.*}}
TCFuture<int> fg_Type(DMibStaticStorage CDescType const *_p) { co_await fg_Wait(); co_return *_p->m_Box.f_Get().m_Value; } // W: the type-argument form
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Type' uses '_p' after a suspension, but it takes it as 'const CDescType *', which refer{{.*}}
TCFuture<int> fg_Pack(DMibStaticStorage CDescPack const *_p) { co_await fg_Wait(); co_return _p->m_Box.m_Bytes[0]; } // W (not reported by 26f5f16ff3ef): an expansion of template template arguments
// CHECK-MESSAGES: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Pack' uses '_p' after a suspension, but it takes it as 'const CDescPack *', which refer{{.*}}
TCFuture<int> fg_PlainArgs(DMibStaticStorage CDescPlain const *_p) { co_await fg_Wait(); co_return _p->m_Box.f_Get().m_Value; } // C: plain type arguments
TCFuture<int> fg_Virtual(DMibStaticStorage ICVirtual const *_p) { co_await fg_Wait(); co_return *_p->f_Get().f_Get().m_Value; } // W (not reported by 26f5f16ff3ef): a virtual by-value result given a template template argument
// CHECK-MESSAGES: :[[@LINE-1]]:61: warning: TCFuture coroutine 'fg_Virtual' uses '_p' after a suspension, but it takes it as 'const ICVirtual *', which re{{.*}}
TCFuture<int> fg_VirtualType(DMibStaticStorage ICVirtualType const *_p) { co_await fg_Wait(); co_return *_p->f_Get().f_Get().m_Value; } // W: the type-argument form
// CHECK-MESSAGES: :[[@LINE-1]]:69: warning: TCFuture coroutine 'fg_VirtualType' uses '_p' after a suspension, but it takes it as 'const ICVirtualType *', {{.*}}
TCFuture<int> fg_VirtualPlain(DMibStaticStorage ICVirtualPlain const *_p) { co_await fg_Wait(); co_return _p->f_Get().f_Get().m_Value; } // C: plain type arguments
