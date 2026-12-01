#pragma once
// A system header (included through -isystem) with refused constructs in defaults (Assignment 22, F1).
struct CSysArr { int a[2]; };
inline int fg_SysDefault(CSysArr _a = {{[1] = 1}}) { return _a.a[0]; }
struct CSysDmi { CSysArr m = {{[1] = 1}}; };
#define DSysMacroDesignated(x) CSysArr x = {{[1] = 1}}
#define DSysMacroLabel(x) void *x = &&LSys; LSys:
extern TV g_SysQ;
void fg_SysNeed(DMibStaticStorage TV _p = g_SysQ);
struct CSysS { DMibStaticStorage TV m_p = g_SysQ; };
struct CSysAgg { CSysArr m = {{[1] = 1}}; int i; };
inline int fg_SysDefault2(int _i = sizeof(char[2]) + [] { CSysArr a = {{[0] = 1}}; return a.a[0]; }()) { return _i; }
template <class T> int fg_SysDefaultT(CSysArr _a = {{[1] = 1}}) { return _a.a[0]; }
struct CSysCtor { CSysCtor(CSysArr _a = {{[1] = 1}}); };
