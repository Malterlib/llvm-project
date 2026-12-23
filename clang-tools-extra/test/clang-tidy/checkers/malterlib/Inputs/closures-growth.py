# Programs whose cost grew with the closures in them. Usage: closures-growth.py nest|twice|calls|cycle|collections|loops Count
#   nest: closures in place, each written in the one before
#   twice: closures in place, each calling the one before twice
#   calls: as twice, of a class with a destructor and with a call that can throw in the innermost one
#   cycle: pointers assigned to each other in a loop, one of them kept by a closure in place
#   collections: as cycle, of pointers to collections, one of them cleared by a closure in place
#   loops: runs of closures with locals and a loop in them, one after the other
import sys

Kind, Count = sys.argv[1], int(sys.argv[2])
print('#include "malterlib-actor-phase.h"')
print('struct CD { int m_V = 0; }; inline CD const *g_p;')
if Kind == 'nest':
    print('void f() { CD L; CD const *p = &L;')
    for i in range(Count):
        print('auto l%d = [&] {' % i)
    print('g_p = p;')
    for i in reversed(range(Count)):
        print('}; l%d();' % i)
    print('}')
elif Kind == 'twice':
    print('void f() { CD L; auto l0 = [&] { g_p = &L; };')
    for i in range(1, Count):
        print('auto l%d = [&] { l%d(); l%d(); };' % (i, i - 1, i - 1))
    print('l%d(); }' % (Count - 1))
elif Kind == 'calls':
    print('#include "malterlib-concurrency.h"')
    print('struct CE { int m_V = 0; ~CE(); }; void fg_Can(CE const &_e); inline CE const *g_e;')
    print('void f() { CE L; auto l0 = [&] { fg_Can(L); g_e = &L; };')
    for i in range(1, Count):
        print('auto l%d = [&] { l%d(); l%d(); };' % (i, i - 1, i - 1))
    print('l%d(); }' % (Count - 1))
elif Kind == 'loops':
    print('#include "malterlib-runs-in-place.h"')
    print('template <typename F> void fg_Each(int _n, DMibRunsGivenFunctionInPlace F &&_f) { while (_n--) _f(_n, nullptr); } void fg_Use(CD const *_p, int _n);')
    print('void f(int x) { CD L;')
    for i in range(Count):
        print('fg_Each(x, [&](int const &_n, CD const *_p) { CD const *q = _p; int a[4] = {}; for (int i = 0; i < _n; ++i) { CD const *r = q; if (a[i & 3]) q = &L; fg_Use(r, i); } });')
    print('g_p = &L; }')
else:
    Entries = Kind == 'collections'
    if Entries:
        print('using CMap = NMib::NContainer::TCMap<int, int>; struct CApp : NMib::NConcurrency::CActor { DMibActorEntries(Destroy) CMap mp_M;')
        print('void f(int x) {')
    else:
        print('void f(int x) { CD L;')
    for i in range(Count):
        print(('CMap *p%d = &mp_M;' if Entries else 'CD const *p%d = &L;') % i)
    print('while (x--) {')
    n = 0
    for i in range(Count):
        for j in range(Count):
            if i != j:
                print('if (x == %d) p%d = p%d;' % (n, i, j))
                n += 1
    print('auto l = [&] { p0->f_Clear(); }; l(); } } };' if Entries else 'auto l = [&] { g_p = p0; }; l(); } }')
