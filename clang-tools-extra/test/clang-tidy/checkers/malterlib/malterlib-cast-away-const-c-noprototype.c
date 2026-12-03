// RUN: %check_clang_tidy -std=c99,c11,c17 %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}"

// After the fifth audit: a function without a prototype (C17 and earlier; in
// C23 `()` is a prototype) takes its arguments as C variable arguments do,
// from the first: a pointer to const given to it is site 6.
#define DMibCastsAwayConst __attribute__((annotate("malterlib-casts-away-const")))
struct SEntry { int m_Value; };
static struct SEntry const gc_Entry = {0};
static struct SEntry g_Entry = {0};

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-non-prototype"
void fg_NoPrototype();
void fg_NoPrototypeCalls(struct SEntry const *_pC, struct SEntry *_pN)
{
	fg_NoPrototype(&gc_Entry); // W [call:NoPrototype]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
	fg_NoPrototype(&g_Entry); // C [call:NoPrototype]
	fg_NoPrototype(_pC); // W [call:NoPrototype]
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: a pointer to const is given here to the C variable arguments of 'fg_NoPrototype', which read it back without const; give a pointer to non-const, or de{{.*}}
	fg_NoPrototype(_pN); // C [call:NoPrototype]
}
#pragma clang diagnostic pop
