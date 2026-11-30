// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit U8: a variably modified type (a pointer to an array of
// variable length, a cast to one) evaluates its sizes, which aren't lowered:
// the function isn't analysed, and its warning names the construct
// (CONTRACTS.md §5.14).
#include "malterlib-actor-phase.h"
struct CHolder { DMibStaticStorage int const *m_p = nullptr; };
CHolder g_H;
void f1(int n) { int Local = 0; char (*pa)[(g_H.m_p = &Local, n)] = nullptr; (void)pa; }
// CHECK-MESSAGES: :[[@LINE-1]]:84: warning: 'f1' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
void f2(int n) { int Local = 0; (void)(char (*)[(g_H.m_p = &Local, n)])nullptr; }
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'f2' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verified or{{.*}}
