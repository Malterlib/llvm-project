#!/usr/bin/env python3
# default-roots-growth.py N: N plain default arguments (each a default's root), a default argument whose root applies
# a default member initializer clang rewrote for the use (`__builtin_LINE()`: a key no root has, added while that root
# is solved), and a store that breaks DMibStaticStorage (mal250-review-default-roots-growth.cpp).
import sys

N = int(sys.argv[1])
Text = '#include "malterlib-actor-phase.h"\nstruct CD { int m_X = 0; };\ninline CD g_D;\nDMibStaticStorage CD const *g_p;\n'
Text += ''.join('int fg_Plain%d(int _x = %d);\n' % (i, i) for i in range(N))
Text += 'struct CWhere { int m_Line = __builtin_LINE(); };\n'
Text += 'void fg_Where(CWhere _Where = CWhere{});\n'
Text += 'void f() {\n  g_p = &g_D;\n' + ''.join('  fg_Plain%d();\n' % i for i in range(N)) + '  fg_Where();\n}\n'
Text += 'void fg_Wrong() {\n  CD Local;\n  g_p = &Local;\n}\n'
sys.stdout.write(Text)
