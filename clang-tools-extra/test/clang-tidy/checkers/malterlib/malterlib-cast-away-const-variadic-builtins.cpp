// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true, malterlib-cast-away-const.ReadOnlyDeclarations: 'CLib::m_fLookup:2;CLib::m_fAll'}}" -- -I %S/Inputs

// The C variable arguments (site 6): the builtins of the variable arguments themselves are no variadic callee
// (va_start's last named parameter isn't read back); a call through a field holding the function's pointer matches
// ReadOnlyDeclarations by the field's qualified name (with or without an index), and the report names the field.
// W reported, C clean.
#include <stdarg.h>
int f1(char const *_pFormat, ...) { va_list List; va_start(List, _pFormat); va_list Copy; va_copy(Copy, List); va_end(Copy); va_end(List); return 0; } // C
int f2(char const *_pFormat, ...) { va_list List; __builtin_va_start(List, _pFormat); __builtin_va_end(List); return 0; } // C
struct CLib { int (*m_fLookup)(void const *, ...); int (*m_fAll)(void const *, ...); int (*m_fOther)(void const *, ...); };
int g1(CLib &_L, char const *_k) { return _L.m_fLookup(nullptr, "key", _k, nullptr); } // C index 2 listed (index 1, a string literal, W)
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: const is taken away here from a string literal{{.*}}
int g2(CLib &_L, char const *_k) { return _L.m_fLookup(nullptr, _k, "key", nullptr); } // W index 1 isn't listed; C index 2
// CHECK-MESSAGES: :[[@LINE-1]]:65: warning: {{.*}}the C variable arguments of the function 'CLib::m_fLookup' points to{{.*}}
int g3(CLib &_L, char const *_k) { return (*_L.m_fAll)(nullptr, _k); } // C every index listed
int g4(CLib &_L, char const *_k) { return _L.m_fOther(nullptr, _k); } // W not listed
// CHECK-MESSAGES: :[[@LINE-1]]:64: warning: {{.*}}the C variable arguments of the function 'CLib::m_fOther' points to{{.*}}
