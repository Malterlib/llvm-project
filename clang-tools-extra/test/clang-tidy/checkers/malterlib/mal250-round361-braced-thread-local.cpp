// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-thread-local-storage %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 361, thread-local finding 1: in list D, as in list B, a braced
// initializer of one value is that value (bracedValue) (lines marked // W
// must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
struct CPlain { int m_Value; };
thread_local CPlain t_X;
inline CPlain g_Shared;
DMibReturnsThreadLocal CPlain *fg_NullBraced(bool b) { CPlain *p{nullptr}; if (b) p = &t_X; return p; } // C (reported by 69332a8f6a53): `{nullptr}`
DMibReturnsThreadLocal CPlain *fg_AddressBraced() { CPlain *p{&t_X}; return p; } // C (reported by 69332a8f6a53): `{&t_X}`
DMibReturnsThreadLocal CPlain &fg_ReferenceBraced() { CPlain &r{t_X}; return r; } // C (reported by 69332a8f6a53): `T &r{t_X}`
DMibReturnsThreadLocal CPlain *fg_ReturnNull() { return {nullptr}; } // C (reported by 69332a8f6a53): `return {nullptr};`
DMibReturnsThreadLocal CPlain *fg_ReturnAddress() { return {&t_X}; } // C (reported by 69332a8f6a53): `return {&t_X};`
DMibReturnsThreadLocal CPlain *fg_Shared() { CPlain *p{&g_Shared}; return p; } // W: what isn't thread-local, braced
// CHECK-MESSAGES: :[[@LINE-1]]:75: warning: 'fg_Shared' is declared to return thread-local data of the thread that calls it (DMibRetur{{.*}}
