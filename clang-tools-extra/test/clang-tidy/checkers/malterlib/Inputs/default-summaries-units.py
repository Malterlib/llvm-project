#!/usr/bin/env python3
# Writes the translation units of mal250-review-default-summaries-units.cpp into the directory given: a.cpp, whose 200
# default arguments make temporaries, and b0.cpp to b3.cpp and c0.cpp to c3.cpp, whose defaults are other expressions
# after 0 to 3 more declarations, so that in one process their defaults come at the addresses of a.cpp's.
import os
import sys

Preamble = '''#include "malterlib-actor-phase.h"
struct CD { int m_X = 0; };
CD const &fg_Id(CD const &_D);
inline CD g_D;
DMibStaticStorage CD const *g_p;
'''


def unit(Name, Default, nPads):
    Text = Preamble + ''.join('int g_Pad%d = 1;\n' % i for i in range(nPads))
    Text += ''.join('CD const *fg_Take%d(CD const &_D = %s);\n' % (i, Default) for i in range(200))
    Text += 'void f() {\n' + ''.join('  g_p = fg_Take%d();\n' % i for i in range(200)) + '}\n'
    with open(os.path.join(sys.argv[1], Name), 'w') as File:
        File.write(Text)


unit('a.cpp', 'CD{}', 0)
for nPads in range(4):
    unit('b%d.cpp' % nPads, 'fg_Id(CD{})', nPads)
    unit('c%d.cpp' % nPads, 'g_D', nPads)
