#!/usr/bin/env python3
# reaching-stores.py SHAPE COUNT: prints a file whose one function has
# stores: COUNT conditional stores and reads of a local in a loop, then a store of something unproven
# bad: the same with such a store in the loop
# chain: COUNT locals, each given the next one's value in a loop
# entries: COUNT stores and reads of an entry in a loop
# arrays: a local array of COUNT elements given COUNT times, small ones, and a pointer to an array's elements set and read
import sys

Shape, Count = sys.argv[1], int(sys.argv[2])
print('#include "malterlib-actor-phase.h"')
print('using namespace NMib::NConcurrency;')
print('typedef char const *TV; inline constexpr char gc_C = 1; bool fg_B(); void fg_Need(DMibStaticStorage TV _p);')
if Shape == 'entries':
	print('struct CE { int m_V = 0; };')
	print('struct CA : CPhaseActor { DMibActorEntries(Destroy) TCMap<int, CE> mp_M; void fp_Need(DMibActorEntriesOf(mp_M) CE *_p);')
	print('void f(CE *_p) { CE *v = nullptr; for (; fg_B();) {')
	for i in range(Count):
		print('if (fg_B()) v = mp_M.f_FindEqual(%d); fp_Need(v);' % i)
	print('} v = _p; fp_Need(v); } };')
elif Shape == 'arrays':
	print('void fg_Take(DMibStaticStorage TV const (&_a)[2]); void fg_Big(DMibStaticStorage TV const (&_a)[%d]);' % Count)
	print('struct CN { DMibStaticStorage TV m_a[2] = {}; }; void f(TV p, CN const &_n) {')
	for i in range(Count // 16):
		print('{ TV a[] = {&gc_C, &gc_C}; fg_Take(a); }')
	print('TV b[] = {%s};' % ', '.join(['&gc_C'] * Count))
	for i in range(Count):
		print('fg_Big(b);')
	print('TV const *q = _n.m_a;')
	for i in range(Count):
		print('if (fg_B()) q = _n.m_a + 1; fg_Need(*q);')
	print('TV c[] = {&gc_C, p}; fg_Take(c); }')
elif Shape == 'chain':
	print('void f(TV p) {')
	print(' '.join('TV v%d = p;' % i for i in range(Count + 1)))
	print('for (int i = 0; i < Count; ++i) {}'.replace('Count', '1'))
	for i in range(Count + 1):
		print('v%d = &gc_C;' % i)
	print('for (; fg_B();) {')
	for i in range(Count):
		print('fg_Need(v%d); v%d = v%d;' % (i, i, i + 1))
	print('} v0 = p; fg_Need(v0); }')
else:
	print('void f(TV p) { TV v = &gc_C; for (; fg_B();) {')
	for i in range(Count):
		print('if (fg_B()) v = %s; fg_Need(v);' % ('p' if Shape == 'bad' and i == Count // 2 else '&gc_C'))
	print('} v = p; fg_Need(v); }')
