// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// PROPOSAL §2.3.8: the two option lists, with their built-in entries (the C
// library's), and the copy and bit-cast lists.
#include "malterlib-cast-away-const.h"

struct CNotListed { void *m_pData; };
int fg_Exec(char const *_pPath, char *const *_pArguments);

// CastsAwayConstFunctions: what is given there is judged as given to a
// parameter declared DMibCastsAwayConst.
void fg_Functions(char const *_pString, char const *_pFind)
{
	char Buffer[8] = "abc";
	*strchr(Buffer, 'a') = 'x'; // C an array of its own
	*strchr(_pString, 'a') = 'x'; // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_pString' of 'strchr' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pString' points to, which 'f{{.*}}
	(void)strstr(_pString, _pFind); // W the first parameter is listed, even when only read
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pString' of 'strstr' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pString' points to, which 'f{{.*}}
	(void)strstr(Buffer, _pFind); // C the second isn't
	char *pEnd = nullptr;
	(void)strtol(_pString, &pEnd, 10); // W the end pointer gives the string back without const
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pString' of 'strtol' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given what '_pString' points to, which 'f{{.*}}
	(void)strtol(Buffer, &pEnd, 10); // C
	(void)strchr("literal", 'a'); // W a string literal
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pString' of 'strchr' is declared DMibCastsAwayConst, so what is given to it may be changed, but here it is given a string literal{{.*}}
}

// ReadOnlyDeclarations: parameters and fields declared without const that
// only read; giving them a site's result consumes it.
void fg_ReadOnly(char const *const *_pArguments, void const *_pData)
{
	execv("/bin/true", (char *const *)_pArguments); // C execv's arguments are listed
	fg_Exec("/bin/true", (char *const *)_pArguments); // W not listed
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: const is taken away here from what '_pArguments' points to, which its callers may give as const; declare '_pArguments' DMibCastsAwayConst so that they{{.*}}
	iovec Io;
	Io.iov_base = (void *)_pData; // C iovec::iov_base is listed
	CNotListed NotListed;
	NotListed.m_pData = (void *)_pData; // W not listed
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: const is taken away here from what '_pData' points to, which its callers may give as const; declare '_pData' DMibCastsAwayConst so that they give only{{.*}}
	iovec Braced{(void *)_pData, 1}; // C listed in braces too
	(void)Io, (void)NotListed, (void)Braced;
}

// MemoryCopyFunctions, BitCastFunctions.
void fg_Copies(int const *_p)
{
	int *pTarget = nullptr;
	memcpy(&pTarget, &_p, sizeof(pTarget)); // W memcpy is listed
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	__builtin_memcpy(&pTarget, &_p, sizeof(pTarget)); // W so is its builtin
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
	*std::bit_cast<int *>(_p) = 1; // W bit_cast is listed
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: the bytes of a pointer to const are copied here into a pointer, a pointer to non-const; copy into a pointer to const{{.*}}
}
