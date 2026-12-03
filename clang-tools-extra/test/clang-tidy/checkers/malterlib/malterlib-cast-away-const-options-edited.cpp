// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true, malterlib-cast-away-const.CastsAwayConstFunctions: '-*;fg_Mine:1', malterlib-cast-away-const.ReadOnlyDeclarations: 'fg_Reads:0;CData::m_pReads;g_pReads', malterlib-cast-away-const.MemoryCopyFunctions: '-*;fg_Copy', malterlib-cast-away-const.BitCastFunctions: 'fg_Bits'}}" -- -I %S/Inputs

// The option lists edited by the configuration: `-*` removes the built-in
// entries, a name adds one.
#include "malterlib-cast-away-const.h"

void fg_Mine(char const *_pFirst, char const *_pSecond);
void fg_Reads(char *_pData);
struct CData { char *m_pReads; char *m_pWrites; };
inline char *g_pReads = nullptr;
void fg_Copy(void *_pTo, void const *_pFrom, unsigned long _Size);
template <typename To, typename From> To fg_Bits(From const &_From);

void fg_Edited(char const *_p)
{
	*strchr(_p, 'a') = 'x'; // C strchr is no longer listed
	fg_Mine(_p, _p); // W the second parameter is listed
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: '_pSecond' of 'fg_Mine' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_p' points to, which 'fg_Edi{{.*}}
	fg_Reads((char *)_p); // C
	CData Data;
	Data.m_pReads = (char *)_p; // C
	Data.m_pWrites = (char *)_p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	g_pReads = (char *)_p; // C a variable listed by its name
	char *pTarget = nullptr;
	fg_Copy(&pTarget, &_p, sizeof(pTarget)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	memcpy(&pTarget, &_p, sizeof(pTarget)); // C memcpy is no longer listed
	*fg_Bits<char *>(_p) = 'x'; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
}
