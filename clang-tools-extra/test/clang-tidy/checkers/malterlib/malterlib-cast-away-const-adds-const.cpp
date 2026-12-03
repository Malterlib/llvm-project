// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -I %S/Inputs

// Decision 7 (CONTRACTS §2.12): a cast that adds const below a level without
// it (`T **` to `T const **`, what -Wcast-qual flags for adding const), through
// which a pointer to const can be stored where a pointer to non-const is read
// back, is a site: reported unless consumed (2.2's closed list), whatever its
// operand's root.
#include "malterlib-cast-away-const.h"

using TEntryConstPointerPointer = CEntry const **;
void fg_TakeSlot(CEntry const **_pp);
void fg_TakeSafe(CEntry const *const *_pp);
void fg_TakeDeclared(DMibCastsAwayConst CEntry const *const *_pp);

// The hazard: a pointer to const stored through the view, read back as a
// pointer to non-const.
void fg_Store(CEntry **_pp)
{
	*const_cast<CEntry const **>(_pp) = &gc_Entry; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	(*_pp)->m_Value = 1;
	*(CEntry const **)_pp = &gc_Entry; // W C-style
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	(TEntryConstPointerPointer(_pp))[0] = &gc_Entry; // W functional
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	CEntry const **pKept = (CEntry const **)_pp; // W kept
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	fg_TakeSlot((CEntry const **)_pp); // W given to a parameter of the same type
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	CEntry const *&rSlot = *(CEntry const **)_pp; // W a reference to the slot kept
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	(void)pKept, (void)rSlot;
}
void fg_Own()
{
	CEntry *pLocal = &g_Entry;
	*(CEntry const **)&pLocal = &gc_Entry; // W its own place: the root doesn't matter
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	const_cast<CEntry const *&>(pLocal) = &gc_Entry; // W a reference cast
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	(CEntry const *&)pLocal = &gc_Entry; // W
// CHECK-MESSAGES: :[[@LINE-1]]:2: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
}

// Consumed: loaded, tested, compared, made const again at the levels above,
// discarded, converted to an integer.
void fg_Consumed(CEntry **_pp, CEntry ***_ppp)
{
	CEntry const *pLoaded = *(CEntry const **)_pp; // C loaded
	int Value = (*(CEntry const **)_pp)->m_Value; // C
	if ((CEntry const **)_pp) {} // C tested
	if ((CEntry const **)_pp == nullptr) {} // C compared
	CEntry const *const *pSafe = (CEntry const **)_pp; // C made const again
	fg_TakeSafe((CEntry const **)_pp); // C
	CEntry const *const &rSafe = *(CEntry const **)_pp; // C bound to a reference to const
	(void)(CEntry const **)_pp; // C discarded
	umint Bits = (umint)(CEntry const **)_pp; // C converted to an integer
	(void)**(CEntry const ***)_ppp; // C three levels, loaded twice
	(void)pLoaded, (void)Value, (void)pSafe, (void)rSafe, (void)Bits;
}
void fg_NotConsumed(CEntry **_pp, CEntry ***_ppp)
{
	fg_TakeDeclared((CEntry const **)_pp); // W made const for a parameter that takes it away again
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	CEntry const **pLevel2 = *(CEntry const ***)_ppp; // W loaded once, the second level kept
// CHECK-MESSAGES: :[[@LINE-1]]:28: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	*(CEntry *const **)_ppp = nullptr; // W const added in the middle
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	(void)pLevel2;
}

// Not a site: every level above made const too; const at the first level.
void fg_Safe(CEntry **_pp, CEntry ***_ppp, CEntry *_p)
{
	fg_TakeSafe((CEntry const *const *)_pp); // C
	CEntry const *const *const *pThree = (CEntry const *const *const *)_ppp; // C
	CEntry *const *const *pMiddle = (CEntry *const **)_ppp; // C made const again at the first level
	(void)(CEntry const *)_p; // C
	(void)pThree, (void)pMiddle;
}

// With a removal in the same cast: both are judged.
void fg_Both(CEntry *const *_pc)
{
	CEntry *pLocal = &g_Entry;
	CEntry *const *pc = &pLocal;
	CEntry const **pBoth = (CEntry const **)pc; // W the removal is its own place, the addition is kept
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	CEntry const *pLoaded = *(CEntry const **)_pc; // C both consumed by the load
	(void)pBoth, (void)pLoaded;
}

// In a template: judged per instantiation, reported once where it is written.
template <typename tf_CType>
void fg_Template(tf_CType **_pp, tf_CType const *_pValue)
{
	*(tf_CType const **)_pp = _pValue; // W in the instantiation with CEntry
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
}
template void fg_Template<CEntry>(CEntry **, CEntry const *);
