// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs
// What came through a closure in place and isn't a part: a step off what a declared call gives, const taken from the source (R169 (a)).
#include "malterlib-actor-phase.h"
struct CD { int m_V = 0; }; struct CBox { CD m_Plain; CD m_a[3]; };
CD *fg_PartOf(DMibReturnsPart() CD *_p);
CD *a02(DMibReturnsPart() CBox *_r) { return [&] { return (fg_PartOf(&_r->m_Plain) + 1); }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'a02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
CD *a03(DMibReturnsPart() CBox *_r) { return [](CD *_p) { return _p; }((fg_PartOf(&_r->m_Plain) + 1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'a03' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
CD *a05(DMibReturnsPart() CBox *_r) { return [](auto *_p) static { return _p; }((fg_PartOf(&_r->m_Plain) + 1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'a05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
CD *a06(DMibReturnsPart() CBox *_r) { auto l = [](CD *_p) { return _p; }; return l((fg_PartOf(&_r->m_Plain) + 1)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:82: warning: 'a06' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
CD *a07(DMibReturnsPart() CBox *_r) { return [](CD *_p) { return _p; }(fg_PartOf(&_r->m_Plain)); } // C
CD *a08(DMibReturnsPart() CBox *_r) { return [](CD *_p) { return _p; }(&_r->m_Plain + 1); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:46: warning: 'a08' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
CD *a09(DMibReturnsPart() CBox *_r) { return [](CD *_p) { return _p; }(&_r->m_a[0] + 1); } // C an element
CD *a11(DMibReturnsPart() CBox *_r) { CD *p = [](CD *_p) { return _p; }(fg_PartOf(&_r->m_Plain)); ++p; return p; } // W stepped after
// CHECK-MESSAGES: :[[@LINE-1]]:111: warning: 'a11' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
CD *b02(DMibReturnsPart() CBox const *_rc) { return [&] { return &const_cast<CBox *>(_rc)->m_Plain; }(); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'b02' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
CD *b05(DMibReturnsPart() CBox const *_rc) { return [](CD *_p) { return _p; }(&const_cast<CBox *>(_rc)->m_Plain); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'b05' is declared to return a part of what it is given (DMibReturnsPart), but what it returns here may not be;{{.*}}
CD *b06(DMibReturnsPart() CBox *_r) { return [&] { return &_r->m_Plain; }(); } // C
CD const *b07(DMibReturnsPart() CBox const *_rc) { return [&] { return &_rc->m_Plain; }(); } // C
