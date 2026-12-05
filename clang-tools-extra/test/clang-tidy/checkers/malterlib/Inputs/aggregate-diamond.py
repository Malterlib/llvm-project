#!/usr/bin/env python3
# aggregate-diamond.py N: simple aggregates A1 to AN, each of two of the one before (a diamond of classes N deep), a
# local of AN, and a store that breaks DMibStaticStorage (mal250-review-aggregate-diamond.cpp).
import sys

N = int(sys.argv[1])
Text = '#include "malterlib-actor-phase.h"\nstruct CD { int m_X = 0; };\ninline CD g_D;\nDMibStaticStorage CD const *g_p;\n'
Text += 'struct A0 { int x; };\n' + ''.join('struct A%d { A%d a, b; };\n' % (i, i - 1) for i in range(1, N + 1))
Text += 'void f() { g_p = &g_D; A%d x; x.a = {}; (void)x; }\n' % N
Text += 'void fg_Wrong() {\n  CD Local;\n  g_p = &Local;\n}\n'
sys.stdout.write(Text)
