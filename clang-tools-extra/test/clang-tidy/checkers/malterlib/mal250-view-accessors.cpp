// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// (K16) DMibReturnsPart() on a member function of a VIEW type (ViewTypes: `TCStr<CStrTraitsPtr_*>`) gives what the
// view designates, as a copy of the view does: returning through the view's own pointer member is as declared, so one
// template accessor's declaration is true of owning and viewing instantiations alike; at the caller
// (KeptConstParameters) the result designates what the view designates (what it keeps), not the view object.
// (K17) The explicit drop at a return, `return fg_Unannotated(s_SafeWrite);` (DMibDropsAnnotation): the function says
// that path is outside its declaration. W: reported in both runs unless marked KEPT; C: clean.
#include "malterlib-actor-phase.h"
struct CStrTraits {};
struct CStrTraitsPtr_Char {};
template <typename t_CTraits> struct TCStorage { DMibOwnedPart char *m_pData = nullptr; };
template <> struct TCStorage<CStrTraitsPtr_Char> { char const *m_pData = nullptr; };
template <typename t_CTraits>
struct TCStr
{
	TCStr() = default;
	TCStr(DMibKeepsArgument char const *_pData);
	DMibReturnsPart() char const *f_GetStr() const { return m_Storage.m_pData; } // C owning and viewing alike
	DMibReturnsPart() char const *f_GetOther() const { return mp_pOther; } // W another pointer, of either
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:60: warning: 'f_GetOther' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:60: warning: 'f_GetOther' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
	TCStorage<t_CTraits> m_Storage;
	char const *mp_pOther = nullptr;
};
using CStrOwning = TCStr<CStrTraits>;
using CStrPtr = TCStr<CStrTraitsPtr_Char>;
int fg_Use(CStrOwning const &_Owning, CStrPtr const &_View) { return _Owning.f_GetStr()[0] + _View.f_GetStr()[0] + _Owning.f_GetOther()[0] + _View.f_GetOther()[0]; }
inline char const *g_p = nullptr;
char const *fg_ReturnView(CStrPtr const &_View) { return _View.f_GetStr(); } // C what the view designates isn't a part of it
char const *fg_ReturnOwning(CStrOwning const &_Owning) { return _Owning.f_GetStr(); } // W a part of the owning string
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:65: warning: '_Owning' is given by reference to const{{.*}}is returned here{{.*}}
void fg_KeepLocal() { char Buffer[4] = {}; CStrPtr View(Buffer); g_p = View.f_GetStr(); } // W the local buffer the view designates kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:72: warning: 'Buffer' ends with its scope{{.*}}
void fg_KeepStatic() { static char s_Buffer[4] = {}; CStrPtr View(s_Buffer); g_p = View.f_GetStr(); } // C
// K17
struct CSink { static int s_SafeWrite; int m_Data[4]; DMibReturnsPart() int &f_At(int _i) { if (_i < 0 || _i >= 4) return fg_Unannotated(s_SafeWrite); return m_Data[_i]; } }; // C dropped explicitly
struct CSinkUndropped { static int s_SafeWrite; int m_Data[4]; DMibReturnsPart() int &f_At(int _i) { if (_i < 0 || _i >= 4) return s_SafeWrite; return m_Data[_i]; } }; // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:132: warning: 'f_At' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:132: warning: 'f_At' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
