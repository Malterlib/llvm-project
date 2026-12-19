// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=KEPT %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later -check-suffixes=OFF %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// DMibAdvancesWithin, on a parameter that is a reference or a pointer to a pointer that isn't const: what the function
// leaves in that pointer is a part of what it held when it was called (a parse step advancing a cursor). At the caller
// the pointer variable designates after the call what it designated before (a returned cursor is a part of the
// argument it was made from, a kept one keeps it). In the function every store into the pointer is null, a step of
// what it held (pointer arithmetic), the address of a part of what one points to, or a part of one by a function
// declared to give it; it is given only to a parameter declared so or one that only reads it. Anything else is
// reported, on a parameter that isn't a pointer to a pointer the annotation is a misuse. W: reported in both runs
// unless marked KEPT; C: clean.
#include "malterlib-actor-phase.h"
void fg_Skip(DMibAdvancesWithin char const *&o_pCursor);
void fg_SkipP(DMibAdvancesWithin char const **_ppCursor);
void fg_Plain(char const *&o_pCursor);
char const *fg_Other();
char const *fg_Part(DMibReturnsPart() char const *_p);
// The caller.
char const *fg_Parse(DMibReturnsPart() char const *_pBegin) { char const *pCursor = _pBegin; fg_Skip(pCursor); return pCursor; } // C
char const *fg_ParseP(DMibReturnsPart() char const *_pBegin) { char const *pCursor = _pBegin; fg_SkipP(&pCursor); return pCursor; } // C
char const *fg_ParsePlain(DMibReturnsPart() char const *_pBegin) { char const *pCursor = _pBegin; fg_Plain(pCursor); return pCursor; } // W without the declaration
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:125: warning: 'fg_ParsePlain' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:125: warning: 'fg_ParsePlain' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be{{.*}}
char const *g_pKept = nullptr;
void fg_KeepAdvanced(char const *_pBegin) { char const *pCursor = _pBegin; fg_Skip(pCursor); g_pKept = pCursor; } // W kept
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:104: warning: '_pBegin' is given by pointer to const{{.*}}
// The function.
void fa1(DMibAdvancesWithin char const *&_p) { ++_p; } // C
void fa2(DMibAdvancesWithin char const *&_p) { _p = _p + 2; } // C
void fa3(DMibAdvancesWithin char const **_pp) { ++*_pp; } // C
void fa4(DMibAdvancesWithin char const *&_p) { char const *pL = _p; ++pL; _p = pL; fg_Skip(_p); fg_SkipP(&_p); } // C a local copy, given on to what is declared so
void fa5(DMibAdvancesWithin char const **_pp) { fg_Skip(*_pp); fg_SkipP(_pp); } // C
void fa6(DMibAdvancesWithin char const *&_p) { _p = nullptr; } // C
void fa7(DMibAdvancesWithin char const *&_p, bool _b) { _p = _b ? _p + 1 : _p; } // C
void fa8(DMibAdvancesWithin char const *&_p) { _p = fg_Part(_p); } // C a part of it by a declared call
void fa9(DMibAdvancesWithin char const *&_p) { _p = &*_p; } // C
void fb1(DMibAdvancesWithin char const **_pp) { *_pp = fg_Other(); } // W
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:56: warning: '_pp' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:56: warning: '_pp' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held{{.*}}
void fb2(DMibAdvancesWithin char const *&_p) { fg_Plain(_p); } // W given to a parameter that isn't declared so
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:57: warning: '_p' is declared to be advanced within what it held (DMibAdvancesWithin){{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:57: warning: '_p' is declared to be advanced within what it held (DMibAdvancesWithin){{.*}}
void fb3(DMibAdvancesWithin char const *&_p, char const *_pOther) { _p = _pOther; } // W another pointer
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:74: warning: '_p' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:74: warning: '_p' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held{{.*}}
// CHECK-MESSAGES-KEPT: :[[@LINE-3]]:74: warning: '_pOther' is given by pointer to const{{.*}}
void fb4(DMibAdvancesWithin char const *&_p) { char const *pL = _p; pL = fg_Other(); _p = pL; } // W the local holds another
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:91: warning: '_p' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:91: warning: '_p' is declared DMibAdvancesWithin, but what is stored into it here may not be within what it held{{.*}}
// Misuses.
void fc1(DMibAdvancesWithin int _i) {} // W not a pointer to a pointer
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:33: warning: '_i' is declared DMibAdvancesWithin, but it is 'int', not a reference or a pointer to a pointer that isn't const{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:33: warning: '_i' is declared DMibAdvancesWithin, but it is 'int', not a reference or a pointer to a pointer that isn't const{{.*}}
void fc2(DMibAdvancesWithin char const *const &_p) {} // W a const pointer can't be advanced
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:48: warning: '_p' is declared DMibAdvancesWithin, but it is 'const char *const &'{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:48: warning: '_p' is declared DMibAdvancesWithin, but it is 'const char *const &'{{.*}}
auto g_fLambda = [](DMibAdvancesWithin char const *&_p) { ++_p; }; // W a lambda's body isn't verified
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:18: warning: a parameter of a lambda is declared DMibAdvancesWithin, which on a lambda is a misuse{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:18: warning: a parameter of a lambda is declared DMibAdvancesWithin, which on a lambda is a misuse{{.*}}
struct CMisplaced { DMibAdvancesWithin char const *m_p = nullptr; }; // W a member
// CHECK-MESSAGES-KEPT: :[[@LINE-1]]:52: warning: 'm_p' is declared with an annotation ('malterlib-advances-within') on a declaration kind it isn't for{{.*}}
// CHECK-MESSAGES-OFF: :[[@LINE-2]]:52: warning: 'm_p' is declared with an annotation ('malterlib-advances-within') on a declaration kind it isn't for{{.*}}
