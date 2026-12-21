// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A C-style or functional cast of a pointer to const to `void *` or to a base loses the const at the first level, as the
// const_cast spelling does (g2 M3).
#include "malterlib-cast-away-const.h"
struct CBase { int m_n = 0; };
struct CD : CBase { int m_V = 0; };
using CVoidPointer = void *;
using CBasePointer = CBase *;
void fg_Take(void *_p);
void f_7(CD const *_p) { fg_Take(const_cast<CD *>(_p)); } // W [9.2.1] the other spelling
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give on{{.*}}
void f_11(CD const *_p) { void const *q = (void const *)_p; (void)q; } // C [9.2.1] the const kept
void f_12(CD *_p) { fg_Take((void *)_p); ((CBase *)_p)->m_n = 1; } // C [9.2.1] none to take
void f_13(DMibCastsAwayConst CD const *_p) { fg_Take((void *)_p); } // C [9.1.1] declared
void f_14() { CD Local; CD const *p = &Local; fg_Take((void *)p); } // C [9.2.4] held without const
bool f_15(CD const *_p, void *_q) { return (void *)_p == _q; } // C [9.2.3] only compared
