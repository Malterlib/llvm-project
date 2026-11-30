// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.Engine: new}}" -- -I %S/Inputs

// Engine audit, lost lines 343 v1:10, 11: stores in the sizes of variably
// modified types; the function isn't analysed (CONTRACTS.md §5.14).
#include "malterlib-actor-phase.h"
struct CHolder { DMibStaticStorage int const *m_p = nullptr; };
CHolder g_H;
int fg_Size(int n)
{
	int Local = 0;
	unsigned long s = sizeof(char[(g_H.m_p = &Local, n)]); // W
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: 'fg_Size' is not analysed by the malterlib checks because it uses a variably modified type; nothing in it is verifi{{.*}}
	typedef char CVla[(g_H.m_p = &Local, n)]; // W
	char a[(g_H.m_p = &Local, n)]; // W
	char (*pa)[(g_H.m_p = &Local, n)] = nullptr; // W
	unsigned long t = sizeof(*(char (*)[(g_H.m_p = &Local, n)])nullptr); // W
	return (int)s + (int)t + (int)sizeof(CVla) + a[0] + (pa ? 1 : 0);
}
