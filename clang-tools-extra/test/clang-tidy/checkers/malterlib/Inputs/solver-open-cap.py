#!/usr/bin/env python3
# solver-open-cap.py N: a local whose address is taken (an OPEN cell) given N distinct string literals, in a switch in
# a loop that reads it (fg_Loop) and in straight-line code after a read (fg_Line); each function then gives the local
# to a DMibStaticStorage global (mal250-review-open-cap.cpp).
import sys

N = int(sys.argv[1])
Text = '#include "malterlib-actor-phase.h"\n'
Text += 'DMibStaticStorage char const *g_pName;\nvoid fg_Take(char const **);\nvoid fg_Use(char const *);\n'
Text += 'void fg_Loop(int _n) {\n  char const *pName = nullptr;\n  fg_Take(&pName);\n'
Text += '  for (int i = 0; i < _n; ++i) {\n    fg_Use(pName);\n    switch (i) {\n'
Text += ''.join('    case %d: pName = "a%d"; break;\n' % (i, i) for i in range(N))
Text += '    }\n  }\n  g_pName = pName;\n}\n'
Text += 'void fg_Line() {\n  char const *pName = nullptr;\n  fg_Take(&pName);\n  fg_Use(pName);\n'
Text += ''.join('  pName = "b%d";\n' % i for i in range(N))
Text += '  g_pName = pName;\n}\n'
sys.stdout.write(Text)
