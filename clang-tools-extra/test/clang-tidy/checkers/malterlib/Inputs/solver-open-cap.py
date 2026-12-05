#!/usr/bin/env python3
# solver-open-cap.py N: a local whose address is taken (an OPEN cell) given N distinct string literals, in a switch in
# a loop that reads it (fg_Loop) and in straight-line code after a read (fg_Line), and a pointer member of a local
# aggregate with a default member initializer (OPEN by row 27) given them in such a switch (fg_Member); each function
# then gives the local or member to a DMibStaticStorage global (mal250-review-open-cap.cpp).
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
Text += 'struct CHolder { char const *m_pName = nullptr; };\n'
Text += 'void fg_Member(int _n) {\n  CHolder Holder;\n  for (int i = 0; i < _n; ++i) {\n    fg_Use(Holder.m_pName);\n    switch (i) {\n'
Text += ''.join('    case %d: Holder.m_pName = "c%d"; break;\n' % (i, i) for i in range(N))
Text += '    }\n  }\n  g_pName = Holder.m_pName;\n}\n'
sys.stdout.write(Text)
