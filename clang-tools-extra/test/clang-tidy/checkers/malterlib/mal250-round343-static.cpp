// RUN: %check_clang_tidy -check-suffix=PARAMETER -std=c++23-or-later %s malterlib-coroutine-reference-parameter %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 343, static-storage finding 1: the enclosing template arguments a
// class answers for include those of an enclosing function template
// specialization or generic lambda call operator, for list F's walk
// (deeplyStatic, cantRefer), the key test and the callable test (lines
// marked // W must warn in one of the two checks, // C must stay clean in
// both).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
template <class T> int fg_Use(T const &);
template <typename T> struct TCOuter { struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; T const &f_Get() const { return *reinterpret_cast<T const *>(m_Bytes); } }; };
template <typename T> auto fg_MakeStorage()
{
	struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; T const &f_Get() const { return *reinterpret_cast<T const *>(m_Bytes); } };
	return CStorage{};
}
inline auto g_fMake = []<typename T>(T) { struct CStorage { alignas(T) unsigned char m_Bytes[sizeof(T)]; T const &f_Get() const { return *reinterpret_cast<T const *>(m_Bytes); } }; return CStorage{}; };
struct CNested { TCOuter<int const *>::CStorage m_Storage; };
struct CLocalNested { decltype(fg_MakeStorage<int const *>()) m_Storage; };
struct CLocalPlain { decltype(fg_MakeStorage<int>()) m_Storage; };
struct CGenericLocal { decltype(g_fMake((int const *)nullptr)) m_Storage; };
// Nested in a class template specialization: the control.
TCFuture<int> fg_Nested(DMibStaticStorage CNested const *_p) { co_await fg_Wait(); co_return *_p->m_Storage.f_Get(); } // W
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:58: warning: TCFuture coroutine 'fg_Nested' uses '_p' after a suspension, but it takes it as 'const CNe{{.*}}
TCFuture<int> fg_LocalNested(DMibStaticStorage CLocalNested const *_p) { co_await fg_Wait(); co_return *_p->m_Storage.f_Get(); } // W (not reported by cc714de033be)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:68: warning: TCFuture coroutine 'fg_LocalNested' uses '_p' after a suspension, but it takes it as 'cons{{.*}}
TCFuture<int> fg_LocalPlain(DMibStaticStorage CLocalPlain const *_p) { co_await fg_Wait(); co_return _p->m_Storage.f_Get(); } // C
TCFuture<int> fg_Generic(DMibStaticStorage CGenericLocal const *_p) { co_await fg_Wait(); co_return *_p->m_Storage.f_Get(); } // W (not reported by cc714de033be)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:65: warning: TCFuture coroutine 'fg_Generic' uses '_p' after a suspension, but it takes it as 'const CG{{.*}}
// A virtual function's by-value result (cantRefer).
struct ICLocal { virtual decltype(fg_MakeStorage<int const *>()) f_Get() const = 0; };
struct ICLocalPlain { virtual decltype(fg_MakeStorage<int>()) f_Get() const = 0; };
TCFuture<int> fg_Virtual(DMibStaticStorage ICLocal const *_p) { co_await fg_Wait(); co_return *_p->f_Get().f_Get(); } // W (not reported by cc714de033be)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:59: warning: TCFuture coroutine 'fg_Virtual' uses '_p' after a suspension, but it takes it as 'const IC{{.*}}
TCFuture<int> fg_VirtualPlain(DMibStaticStorage ICLocalPlain const *_p) { co_await fg_Wait(); co_return _p->f_Get().f_Get(); } // C
// The callable test: a virtual function's parameter that holds a callable in bytes.
struct CVisitor { void operator()(int const *) const; };
struct CVisit { virtual void f_Visit(decltype(fg_MakeStorage<CVisitor>()) const &_Box) const; int m_X = 0; };
struct CVisitPlain { virtual void f_Visit(decltype(fg_MakeStorage<int>()) const &_Box) const; int m_X = 0; };
TCFuture<int> fg_Visit(DMibStaticStorage CVisit const *_p) { co_await fg_Wait(); co_return fg_Use(*_p); } // W (not reported by cc714de033be)
// CHECK-MESSAGES-PARAMETER: :[[@LINE-1]]:56: warning: TCFuture coroutine 'fg_Visit' uses '_p' after a suspension, but it takes it as 'const CVis{{.*}}
TCFuture<int> fg_VisitPlain(DMibStaticStorage CVisitPlain const *_p) { co_await fg_Wait(); co_return fg_Use(*_p); } // C
// The key test.
using CPointerKey = decltype(fg_MakeStorage<int const *>());
using CPlainKey = decltype(fg_MakeStorage<int>());
struct CEntry { int m_Value = 0; CIntrusiveTestLink m_TestLink; };
namespace NR343
{
	template <typename T> struct DMibIntrusiveCollection TCFree
	{
		using value_type = T;
		T *f_Pop();
		void f_InsertLast(T *_p);
		T *f_FromPointer(CPointerKey const &_Key);
		T *f_FromPointer(CPointerKey const &_Key) const;
		T *f_FromPlain(CPlainKey const &_Key);
		T *f_FromPlain(CPlainKey const &_Key) const;
	};
}
struct CApp : CDistributedAppActor
{
	void f_Verify()
	{
		mp_pCurrent = mp_Free.f_FromPointer(CPointerKey{}); // W (not reported by cc714de033be)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:17: warning: 'mp_pCurrent' is declared to point to an entry of 'mp_Pool' (DMibActorEntriesOf), but what{{.*}}
// CHECK-MESSAGES-PHASE: :[[@LINE-2]]:39: warning: 'mp_Free' is declared to hold entries of 'mp_Pool' (DMibActorEntriesOf), but what is given{{.*}}
		mp_pCurrent = mp_Free.f_FromPlain(CPlainKey{}); // C
	}
	DMibActorEntries(Destroy) TCLinkedList<CEntry> mp_Pool;
	DMibActorEntriesOf(mp_Pool) NR343::TCFree<CEntry> mp_Free;
	DMibActorEntriesOf(mp_Pool) CEntry *mp_pCurrent = nullptr;
};
