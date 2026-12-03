# Writes two functions declared DMibReturnsThreadLocal, each returning the last
# of a chain of the given number of locals, each initialized from the one
# before: the first chain starts at a thread_local variable, the second at a
# global.
import sys

Count = int(sys.argv[1])
print('#include "malterlib-actor-phase.h"')
print("struct CPlain { int m_Value; };")
print("inline thread_local CPlain t_X;")
print("extern CPlain g_Shared;")
for Name, Start in (("fg_Right", "&t_X"), ("fg_Wrong", "&g_Shared")):
    print(f"DMibReturnsThreadLocal CPlain *{Name}() {{")
    print(f"  CPlain *p0 = {Start};")
    for Index in range(1, Count):
        print(f"  CPlain *p{Index} = p{Index - 1};")
    print(f"  return p{Count - 1};")
    print("}")
