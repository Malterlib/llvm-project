// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs --embed-dir=%S/Inputs

// A static initializer written with C++26 `#embed` (an array of bytes made of a file) is analysed: its elements are numbers,
// which point nowhere and run nothing, so nothing in it is refused; the root is as one written with integer literals. C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
void fg_Keeps(DMibKeepsArgument char const *_pData);
void fg_Name(DMibStaticStorage char const *_pFile);
static unsigned char const gc_Script[] =
{
#embed "mal250-embed.bin"
};
static unsigned char const gc_Terminated[] =
{
#embed "mal250-embed.bin"
	, 0
};
static char const gc_Mixed[] =
{
	'a',
#embed "mal250-embed.bin"
	, 'b'
};
void fg_Use()
{
	fg_Name(gc_Mixed); // C: a variable of static storage duration
	char Local[4] = {};
	fg_Name(Local); // W: the unit is analysed (the declarations are verified)
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: '_pFile' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
}
