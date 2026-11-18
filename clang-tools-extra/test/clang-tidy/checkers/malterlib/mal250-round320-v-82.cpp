// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-82: an actor call verifies the converted value, not the forwarding operand. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
int g_G;
int *fg_Unknown();
void fg_Need(DMibStaticStorage int *);
struct CConvertible { operator int *() const { return fg_Unknown(); } } g_Converter;
struct CA : CActor { void f_Run(DMibStaticStorage int *_p); };
void fg_Queue(TCActor<CA> _Actor)
{
	fg_Need(g_Converter); // W
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '' is declared to point to what has static storage duration {{.*}}
	_Actor(&CA::f_Run, g_Converter); // W
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: '_p' is declared to point to what has static storage duratio{{.*}}
	_Actor(&CA::f_Run, &g_G); // C
	_Actor(&CA::f_Run, nullptr); // C
	_Actor(&CA::f_Run, static_cast<int *>(nullptr)); // C
	fg_Need(nullptr); // C
}
