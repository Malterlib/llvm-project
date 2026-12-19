// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// A function declared DMibUnverified: its declarations are taken as given, so no site in its BODY is reported (the
// integer and pointer conversions and the const removal of the framework's primitives); the same body without it is
// (W reported, C clean). Its callers are judged as anywhere else.
#include "malterlib-actor-phase.h"
typedef unsigned long umint;
struct CLink { CLink *m_pNext = nullptr; };
DMibUnverified CLink *fg_GetPtr(CLink const *_pSrc) { return (CLink *)((umint)_pSrc & ~umint(1)); } // C
CLink *fg_GetPtrVerified(CLink const *_pSrc) { return (CLink *)((umint)_pSrc & ~umint(1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:55: warning: const is taken away here from what '_pSrc' points to{{.*}}
struct CEmpty
{
	static constexpr char mc_Data[1] = {0};
	DMibUnverified char *f_MutableData() const { return const_cast<char *>(mc_Data); } // C
	char *f_MutableDataVerified() const { return const_cast<char *>(mc_Data); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: const is taken away here from 'mc_Data'{{.*}}
};
