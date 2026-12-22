#!/usr/bin/env python3
"""Prints a member function with N pointers, each assigned every other one, and
a closure in place that clears what the first one points to, and a function
where such a closure keeps one."""

import sys

n = int(sys.argv[1])


def web(kind, first):
    print("  %s *p0 = %s;" % (kind, first))
    for i in range(1, n):
        print("  %s *p%d = p0;" % (kind, i))
    for i in range(n):
        for j in range(n):
            if i != j:
                print("  if (x == %d) p%d = p%d;" % (i * n + j, i, j))


print('#include "malterlib-actor-phase.h"')
print("using CMap = NMib::NContainer::TCMap<int, int>;")
print("inline int const *g_q;")
print("struct CA : NMib::NConcurrency::CPhaseActor {")
print("DMibActorEntries(Destroy) CMap mp_M;")
print("void f_Collection(int x) {")
web("CMap", "&mp_M")
print("  auto l = [&] { p0->f_Clear(); }; l();")
print("}")
print("};")
print("void f_Kept(int x) {")
print("  int L = 0;")
web("int const", "&L")
print("  auto l = [&] { g_q = p0; }; l();")
print("}")
