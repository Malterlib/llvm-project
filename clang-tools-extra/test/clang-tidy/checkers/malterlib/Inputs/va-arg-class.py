#!/usr/bin/env python3
# va-arg-class.py K: K stores and a noexcept call, then `va_arg` of a class from a `va_list` parameter (a pointer
# register on x86-64 Linux), so that the read's call is the (2K + 2)th instruction of its block
# (mal250-review-va-arg-class.cpp).
import sys

K = int(sys.argv[1])
Text = '#include <stdarg.h>\n#include "malterlib-actor-phase.h"\nstruct CD { int m_X = 0; };\ninline CD g_D;\n'
Text += 'DMibStaticStorage CD const *g_p;\nvoid fg_Nothing() noexcept;\nstruct CPod { int m_A; int m_B; };\n'
Text += 'void f(va_list _Args) {\n' + '  g_p = &g_D;\n' * K + '  fg_Nothing();\n'
Text += '  CPod Pod = va_arg(_Args, CPod);\n  (void)Pod;\n}\n'
Text += 'void fg_Wrong() {\n  CD Local;\n  g_p = &Local;\n}\n'
sys.stdout.write(Text)
