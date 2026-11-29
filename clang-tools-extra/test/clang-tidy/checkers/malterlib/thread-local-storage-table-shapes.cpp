// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// What is stored or returned of the two shapes the effect table gave wrongly:
// `x ?: y` of a class, whose result is a copy, not x, and `co_return` of
// braces, which returns the list converted to the promise's parameter, as a
// plain `return` does.

#include "malterlib-concurrency.h"

using NMib::NConcurrency::TCFuture;

thread_local int t_Value;
struct CObject {
  int m_Value;
  explicit operator bool() const;
};
thread_local CObject t_Object;
CObject fg_Make();
struct CHolder {
  const CObject &m_Object;
};

// A temporary copy is bound, nothing thread-local is stored.
void fg_Conditional() { static CHolder s_Holder{t_Object ?: fg_Make()}; } // C
// The same with `?:`.
void fg_Ternary() { static CHolder s_Holder{true ? t_Object : fg_Make()}; } // C
// The object itself is.
void fg_Bound() { static CHolder s_Holder{t_Object}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a reference to thread-local data is stored in the member 'm_Object'
int *g_pValue;
int *fg_Pointer();
// Of a pointer, the value is the common expression's.
void fg_PointerConditional() { g_pValue = fg_Pointer() ?: &t_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: a pointer to thread-local data is stored in the variable 'g_pValue'

TCFuture<int> fg_Work();
struct CPair {
  int *m_pFirst;
  int *m_pSecond;
};
int *fg_Plain() { return &t_Value; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a pointer to thread-local data is returned
TCFuture<int *> fg_Returned() {
  co_await fg_Work();
  co_return &t_Value; // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: a pointer to thread-local data is returned
}
// Braces: the list converted to `CPair`, given to `return_value`.
TCFuture<CPair> fg_ReturnedBraces() {
  co_await fg_Work();
  co_return {&t_Value, nullptr}; // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: a pointer to thread-local data is stored in the member 'm_pFirst'
}
CPair fg_PlainBraces() { return {&t_Value, nullptr}; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to thread-local data is stored in the member 'm_pFirst'
