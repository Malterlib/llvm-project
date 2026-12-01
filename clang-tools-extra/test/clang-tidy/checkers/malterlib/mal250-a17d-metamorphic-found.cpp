// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Assignment 17d, item 6: differences of the metamorphic gate once its pattern matched the result message: a class
// converted by `return_value`, a future of a reference, and a nested lambda's capture of an enclosing copy.
#include "malterlib-actor-phase.h"
// Found by the metamorphic gate once its pattern matched the result message (Assignment 17d, item 6).
using namespace NMib::NConcurrency;
int *fg_Unknown();
int g_G;
DMibStaticStorage int *g_pStatic = &g_G;
void fg_Keep(DMibStaticStorage int *_p);
struct CConvertible { operator int *() const { return fg_Unknown(); } } g_Converter;
// A class given to `co_return` is converted in `return_value`'s body, which isn't read: unproven.
DMibStaticStorage TCFuture<int *> fg_Converted() { co_return g_Converter; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: 'fg_Converted' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here m{{.*}}
DMibStaticStorage TCFuture<int *> fg_Plain() { co_return &g_G; } // C
struct CStatic { int m_i = 0; };
inline constexpr CStatic gc_Static{};
DMibStaticStorage TCFuture<CStatic const &> fg_Reference() { co_return gc_Static; } // C a future of a reference: no conversion
// A future of a reference gives the reference itself: a mutable view of the slot leaves.
struct CDesc {};
struct COperation { DMibStaticStorage CDesc const *m_pDescription = nullptr; };
TCFuture<CDesc const *&> fg_Slot(COperation &_Operation) { co_return _Operation.m_pDescription; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:70: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or gi{{.*}}
TCFuture<CDesc const *const &> fg_SlotConst(COperation &_Operation) { co_return _Operation.m_pDescription; } // C a const view
TCFuture<CDesc const *> fg_Value(COperation &_Operation) { co_return _Operation.m_pDescription; } // C the value
// A lambda inside one that captured the annotated parameter by copy refers to that copy, not the parameter.
void fg_Mutable(DMibStaticStorage int *_p)
{
	int Local = 0;
	[_p, &Local]() mutable
	{
		_p = &Local;
		fg_Keep([&] [[clang::annotate("malterlib-static-storage")]] () -> int * { return _p; }()); // W the mutable copy
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'operator()' is declared to give what has static storage duration (DMibStaticStorage), but what it returns here may{{.*}}
	}();
}
void fg_Direct(DMibStaticStorage int *_p)
{
	fg_Keep([&] [[clang::annotate("malterlib-static-storage")]] () -> int * { return _p; }()); // C the parameter itself
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:11: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
}
void fg_ByReference(DMibStaticStorage int *_p)
{
	[&]() { fg_Keep([&] [[clang::annotate("malterlib-static-storage")]] () -> int * { return _p; }()); }(); // C by reference throughout
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
// CHECK-MESSAGES: :[[@LINE-2]]:19: warning: '_p' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or given here whe{{.*}}
}
// A view returned is seen through the function's result type: a reference to const can't change the slot.
inline COperation g_Operation;
CDesc const *const &fg_SlotRefConst() { return g_Operation.m_pDescription; } // C
CDesc const *&fg_SlotRef() { return g_Operation.m_pDescription; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:37: warning: 'm_pDescription' is declared to point to what has static storage duration (DMibStaticStorage), but is changed or gi{{.*}}
