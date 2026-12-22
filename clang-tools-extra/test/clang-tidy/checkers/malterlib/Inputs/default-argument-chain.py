#!/usr/bin/env python3
"""Prints N functions, each with two default arguments that call the one before, the first of which can throw."""
import sys

n = int(sys.argv[1])
print("thread_local int t_V; int g_V; int *g_p;")
print("int f0();")
for i in range(1, n):
    print("int f%d(int _a = f%d(), int _b = f%d()) noexcept;" % (i, i - 1, i - 1))
print("void fg_Do() { int *l = &t_V; try { f%d(); l = &g_V; } catch (...) { } g_p = l; }" % (n - 1))
