// RUN: %check_clang_tidy %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" -- -std=c17

// C: casts take const away as in C++; an implicit conversion that discards
// const, a warning in C, is a site too, judged like the cast it stands for
// (decision 6, CONTRACTS §2.12).
#define DMibCastsAwayConst __attribute__((annotate("malterlib-casts-away-const")))
struct SEntry { int m_Value; };
static struct SEntry const gc_Entry = {0};
static struct SEntry g_Entry = {0};
typedef unsigned long umint;

void fg_Write(struct SEntry const *_p)
{
	((struct SEntry *)_p)->m_Value = 1; // W
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
}
void fg_Own(void)
{
	struct SEntry Local = {0};
	((struct SEntry *)(struct SEntry const *)&Local)->m_Value = 1; // C
	((struct SEntry *)&gc_Entry)->m_Value = 1; // W a const object
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
	((struct SEntry *)(umint)&g_Entry)->m_Value = 1; // C peels to a pointer to non-const
}
int fg_Read(struct SEntry const *_p)
{
	return ((struct SEntry *)_p)->m_Value; // C loaded
}

// Decision 6: implicit conversions that drop const.
void fg_Take(struct SEntry *_p);
void fg_TakeSlot(int **_pp);
struct SEntry *fg_Implicit(struct SEntry const *_p, DMibCastsAwayConst struct SEntry const *_pDeclared, int const **_ppConst)
{
	struct SEntry *p = _p; // W an unannotated parameter
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	p->m_Value = 1;
	struct SEntry *pDeclared = _pDeclared; // C declared so
	struct SEntry Local = {0};
	struct SEntry const *pLocal = &Local;
	struct SEntry *pOwn = pLocal; // C its own local, through a pointer local written once
	pOwn = (struct SEntry const *)&Local; // C
	struct SEntry *pConstObject = &gc_Entry; // W a const object
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: const is taken away here from 'gc_Entry', which is declared const, so changing it through what is made here is undefined; declare it without const, or{{.*}}
	fg_Take(_p); // W an argument
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	fg_Take(&Local); // C
	int **ppLevel2 = _ppConst; // W the second level
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: const is taken away here from what '_ppConst' points to, which its callers may give as const; declare '_ppConst' DMibCastsAwayConst so that they give {{.*}}
	fg_TakeSlot(_ppConst); // W
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: const is taken away here from what '_ppConst' points to, which its callers may give as const; declare '_ppConst' DMibCastsAwayConst so that they give {{.*}}
	void *pVoid = (void const *)_p; // W through void
// CHECK-MESSAGES: :[[@LINE-1]]:16: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	struct SEntry *pFromVoid = pVoid; // C a pointer to non-const already
	(void)p, (void)pDeclared, (void)pConstObject, (void)ppLevel2, (void)pFromVoid;
	if (pLocal)
		return _p; // W returned
// CHECK-MESSAGES: :[[@LINE-1]]:10: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	return pOwn; // C
}
void fg_Safely(int **_pp, int volatile *_pVolatile)
{
	int const *const *ppSafe = _pp; // C adds const below safely (C warns, -Wcast-qual doesn't)
	int *pNotVolatile = _pVolatile; // C drops volatile only
	(void)ppSafe, (void)pNotVolatile;
}

// Decision 7 in C: const added below a level without it, by an implicit
// conversion or a cast: reported unless consumed.
void fg_TakeConstSlot(int const **_pp);
void fg_TakeSafeSlot(int const *const *_pp);
static int const gc_Int = 0;
void fg_AddsBelow(int **_pp)
{
	int const **pKept = _pp; // W
// CHECK-MESSAGES: :[[@LINE-1]]:22: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	fg_TakeConstSlot(_pp); // W
// CHECK-MESSAGES: :[[@LINE-1]]:19: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	fg_TakeSafeSlot(_pp); // C every level above made const
	*(int const **)_pp = &gc_Int; // W a cast
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is added here below a level that isn't const, through which a pointer to const can be stored where a pointer to non-const is read back; make the{{.*}}
	int const *pLoaded = *(int const **)_pp; // C loaded
	(void)pKept, (void)pLoaded;
}

// The first audit's cause A in C: through an integer and back.
void fg_IntegerBack(int const *_p)
{
	int *r = (int *)(umint)(int *)_p; // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	int Local = 0;
	int *s = (int *)(umint)(int *)(int const *)&Local; // C
	(void)r, (void)s;
}

// The second audit's tags in C: pieces of a pointer put together again
// leave no whole pointer operand, so they aren't a constant.
void fg_Pieces(int const *_p, int *_pN)
{
	int *s = (int *)(((umint)_p & 0xFFF) | ((((umint)_p >> 12) & 0xFFF) << 12) | ((((umint)_p >> 24) & 0xFFF) << 24)); // W
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: a pointer to non-const is made here from an integer made from more than one pointer, so what it points to can't be told; make it from one pointer, or {{.*}}
	int *t = (int *)(((umint)_p & 1) | (umint)_pN); // C the tag-merge idiom
	int *u = (int *)(umint)(unsigned)(umint)_p; // W truncated and widened back
// CHECK-MESSAGES: :[[@LINE-1]]:11: warning: const is taken away here from what '_p' points to, which its callers may give as const; declare '_p' DMibCastsAwayConst so that they give only what ma{{.*}}
	(void)s, (void)t, (void)u;
}

// After the fourth audit: the type table in C. An atomic pointer is a wrapper
// the level walk looks through (the audit's _Atomic forms), also in an
// implicit conversion; a pointer with `counted_by` is one too.
void fg_AtomicCast(int const *_Atomic *_pp, DMibCastsAwayConst int const *_Atomic *_qq)
{
	**(int *_Atomic *)_pp = 1; // W [type2:Atomic] level 2 through _Atomic
// CHECK-MESSAGES: :[[@LINE-1]]:4: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**(int *_Atomic *)_qq = 1; // C [type2:Atomic]
}
// Converting between pointers to atomics of different types is an error by
// default in C; written anyway, it is the implicit conversion that drops const.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wincompatible-pointer-types"
void fg_AtomicImplicit(int const *_Atomic *_pp, DMibCastsAwayConst int const *_Atomic *_qq)
{
	int *_Atomic *pp = _pp; // W [type2:Atomic] an implicit conversion dropping const at level 2
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**pp = 1;
	int *_Atomic *qq = _qq; // C [type2:Atomic]
	**qq = 1;
}
#pragma clang diagnostic pop
void fg_AtomicTarget(_Atomic(int const *) *_pp, DMibCastsAwayConst _Atomic(int const *) *_qq)
{
	_Atomic(int *) *pp = (_Atomic(int *) *)_pp; // W [type2:Atomic]
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**pp = 1;
	_Atomic(int *) *qq = (_Atomic(int *) *)_qq; // C [type2:Atomic]
	**qq = 1;
}
void fg_AtomicMade(int const **_pp, DMibCastsAwayConst int const **_qq)
{
	int *_Atomic *pp = (int *_Atomic *)_pp; // W [type2:Atomic] level 2 const lost, the pointer made atomic
// CHECK-MESSAGES: :[[@LINE-1]]:21: warning: const is taken away here from what '_pp' points to, which its callers may give as const; declare '_pp' DMibCastsAwayConst so that they give only what {{.*}}
	**pp = 1;
	int *_Atomic *qq = (int *_Atomic *)_qq; // C [type2:Atomic]
	**qq = 1;
}
struct SCounted
{
	int m_n;
	int const *__attribute__((counted_by(m_n))) m_p;
	DMibCastsAwayConst int const *__attribute__((counted_by(m_n))) m_q;
};
void fg_Counted(struct SCounted *_s)
{
	*(int *)_s->m_p = 1; // W [type1:CountAttributed]
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: const is taken away here from what 'm_p' points to, which it may have been given as const; take the const away where it is given its value, or declare{{.*}}
	*(int *)_s->m_q = 1; // C [type1:CountAttributed]
}

