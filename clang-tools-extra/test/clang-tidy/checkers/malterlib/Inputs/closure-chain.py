#!/usr/bin/env python3
"""Prints N closures, each calling the one before twice, the last called in a try: the first can be left by an exception."""
import sys

n = int(sys.argv[1])
print("thread_local int t_V; int *g_p; void fg_May();")
print("void fg_Do()")
print("{")
print("\tint *l = nullptr;")
print("\tauto c0 = [&] { l = &t_V; fg_May(); l = nullptr; };")
for i in range(1, n):
    print("\tauto c%d = [&] { c%d(); c%d(); };" % (i, i - 1, i - 1))
print("\ttry { c%d(); } catch (...) { }" % (n - 1))
print("\tg_p = l;")
print("}")
