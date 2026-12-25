// The size of a variable-length array type is evaluated where the type is named, so a listed cast that names one does more than cast.
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NProject::h78'}}" %s -- -std=c++23 -Wno-everything -I %S/Inputs 2>&1 | FileCheck %s --check-prefixes=CHECK,DECL --allow-unused-prefixes --implicit-check-not='{{warning|error}}:'
// RUN: clang-tidy --checks='-*,malterlib-actor-phase,malterlib-coroutine-actor-reference,malterlib-actor-dispatch-this' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', MoveFunctions: '::NProject::h78'}}" %s -- -std=c++23 -Wno-everything -DSEEN -I %S/Inputs 2>&1 | FileCheck %s --check-prefixes=CHECK,SEEN --allow-unused-prefixes --implicit-check-not='{{warning|error}}:'
#include "malterlib-async-destroy.h"
#include "malterlib-actor-phase.h"
struct CApp; int fg_ReadApp(CApp &_App);
namespace NProject { inline CApp &h78(CApp &_V) { typedef int CA[fg_ReadApp(_V)]; return _V; } }
// CHECK: :[[@LINE-1]]:51: warning: 'h78' is listed as a move or a forward (MoveFunctions, ForwardFunctions), which its callers take for a cast of its argument, but its body does more here; only return the parameter through casts to a reference or a pointer, or take it off the list [malterlib-actor-phase]
struct CApp : CActor { int mp_n = 0; };
struct COther : CActor { CApp *mp_pApp = nullptr;
	void v1_w() { CApp &App = *mp_pApp; auto &&Same = NProject::h78(App); }
};
