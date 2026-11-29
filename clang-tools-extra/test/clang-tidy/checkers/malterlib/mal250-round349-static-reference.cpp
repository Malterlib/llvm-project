// RUN: %check_clang_tidy -check-suffix=PHASE -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -check-suffix=CAPTURE -std=c++23-or-later %s malterlib-coroutine-reference-capture %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 349, static-storage findings 1 and 2: DMibStaticStorage on a
// reference whose referent is a pointer, another reference, a view, an
// iterator or a handle is a misuse, reported at the declaration and credited
// nowhere (a parameter, a member, a result); a reference to an ordinary class
// object stays valid. Any annotation of this work on a declaration kind it
// isn't for (a type alias, an enumeration, a class where it has no class
// form) is reported at the declaration (lines marked // W must warn in one of
// the checks, // C must stay clean).
#include "malterlib-actor-phase.h"
TCFuture<int> fg_Wait();
struct CStrPtr { char const *m_pStr = nullptr; char const &f_Get() const; };
struct CPlainObject { int m_X = 0; };
using CMap = NMib::NContainer::TCMap<int, int>;
auto fg_View(DMibStaticStorage CStrPtr const &_View) { return [&_View]() -> TCFuture<int> { co_await fg_Wait(); co_return _View.f_Get(); }; } // W (not reported by 7a287ed2a9e1): a reference to a view, its capture not credited
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:47: warning: '_View' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is on{{.*}}
// CHECK-MESSAGES-CAPTURE: :[[@LINE-2]]:65: warning: a TCFuture coroutine lambda captures '_View' by reference but is not called directly where '_View' is, so it c{{.*}}
auto fg_Iterator(DMibStaticStorage CMap::CIterator const &_It) { return [&_It]() -> TCFuture<int> { co_await fg_Wait(); co_return *_It; }; } // W (not reported by 7a287ed2a9e1): a reference to an iterator
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:59: warning: '_It' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is only{{.*}}
// CHECK-MESSAGES-CAPTURE: :[[@LINE-2]]:75: warning: a TCFuture coroutine lambda captures '_It' by reference but is not called directly where '_It' is, so it can r{{.*}}
auto fg_Pointer(DMibStaticStorage int const *const &_rp) { return [&_rp]() -> TCFuture<int> { co_await fg_Wait(); co_return *_rp; }; } // W a reference to a pointer
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:53: warning: '_rp' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is only{{.*}}
// CHECK-MESSAGES-CAPTURE: :[[@LINE-2]]:69: warning: a TCFuture coroutine lambda captures '_rp' by reference but is not called directly where '_rp' is, so it can r{{.*}}
auto fg_Object(DMibStaticStorage CPlainObject const &_Object) { return [&_Object]() -> TCFuture<int> { co_await fg_Wait(); co_return _Object.m_X; }; } // C a reference to an ordinary class object
auto fg_PlainView(CStrPtr const &_View) { return [&_View]() -> TCFuture<int> { co_await fg_Wait(); co_return _View.f_Get(); }; } // W the unannotated control
// CHECK-MESSAGES-CAPTURE: :[[@LINE-1]]:52: warning: a TCFuture coroutine lambda captures '_View' by reference but is not called directly where '_View' is, so it c{{.*}}
struct CHold { DMibStaticStorage CStrPtr const &m_View; }; // W (not reported by 7a287ed2a9e1): a member
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:49: warning: 'm_View' is declared to point to what has static storage duration (DMibStaticStorage), but the annotation is o{{.*}}
DMibStaticStorage CStrPtr const &fg_ViewResult(); // W (not reported by 7a287ed2a9e1): a result
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:34: warning: 'fg_ViewResult' is declared to point to what has static storage duration (DMibStaticStorage), but the annotati{{.*}}
// A declaration kind it isn't for.
using CStaticPtr DMibStaticStorage = int const *; // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CStaticPtr' is declared with an annotation ('malterlib-static-storage') on a declaration kind it isn't for (a{{.*}}
struct DMibStaticStorage CClass { int m_X; }; // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:26: warning: 'CClass' is declared with an annotation ('malterlib-static-storage') on a declaration kind it isn't for (a typ{{.*}}
enum DMibStaticStorage EKind { EKind_A }; // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:24: warning: 'EKind' is declared with an annotation ('malterlib-static-storage') on a declaration kind it isn't for (a type{{.*}}
struct DMibSetInConstructor CFixedClass { int m_X; }; // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:29: warning: 'CFixedClass' is declared with an annotation ('malterlib-set-in-constructor') on a declaration kind it isn't f{{.*}}
using CPartAlias DMibReturnsPart() = int; // W (not reported by 7a287ed2a9e1)
// CHECK-MESSAGES-PHASE: :[[@LINE-1]]:7: warning: 'CPartAlias' is declared with an annotation ('malterlib-returns-part') on a declaration kind it isn't for (a t{{.*}}
struct DMibKeepsGivenFunction CKeeperClass { template <typename F> CKeeperClass(F &&_f) {} }; // C the class form
