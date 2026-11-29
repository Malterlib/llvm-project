#pragma clang system_header
// Round 342: macros written in a system header, which a finding spelled
// in them is reported at the expansion of.
#define DSysStdMove(x) ::NMib::fg_Move(x)
#define DSysStaticTake(p) fg_Need(p)
#define DSysReturn(x) return x
