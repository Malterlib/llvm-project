// RUN: clang-tidy --checks='-*,malterlib-thread-local-storage' --config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-thread-local-storage.DebugLowering: count}}" %s -- -std=c++23 -I %S/Inputs 2>/dev/null | FileCheck %s

// Assignment 52 item 3: two false violations of the debug verifier (`count`) on valid code. Irreducible flow (a `goto`
// into a loop, fg_Irreducible) was "a normal edge back to a block that doesn't dominate it": the end-point walks now
// take such an edge as the way it is and skip only loops' back edges. A non-void function control can flow off the end
// of (fg_FallsOff: undefined only where it happens) was "a normal exit of a root returning a value without a ret": a
// body that can fall off its end isn't asked that.
struct CObject { CObject(); ~CObject(); };
void use(int);
void fg_Irreducible(int c)
{
	if (c)
		goto L2;
L1:
	{
		CObject Object;
		use(1);
	}
L2:
	use(2);
	if (c > 3)
		goto L1;
}
int fg_FallsOff(int c)
{
	CObject Object;
	if (c)
		return 1;
}

// CHECK: lowering-verify-roots 2
// CHECK-NOT: lowering-verify{{ |-at }}
