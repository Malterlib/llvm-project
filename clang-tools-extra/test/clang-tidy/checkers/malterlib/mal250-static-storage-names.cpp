// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// DMibStaticStorage on the names a library passes around (a file or function name): (a) what a parameter declared so
// designates has static storage and never ends, so keeping it in a member or variable declared so, or returning it from a
// function whose result is declared so, is no lifetime question; kept anywhere else it still is. (b) A view of a static
// pointer given to a parameter that may change it (a forwarding reference bound to the pointer) still is "given where what
// it is set to can't be told": the declaration decides, so a formatter that only reads takes the value by value or by
// reference to const. (c) A pointer to a function with a DMibStaticStorage parameter: the pointer type's own parameter
// carries the declaration, a pointer that doesn't carry it is reported where the function is formed, one that does isn't, the explicit drop is a function declared
// DMibDropsAnnotation, and a call through the pointer verifies its argument as a declared function's. (d) An argument whose
// only reaching value is null satisfies the parameter. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
struct CViolation
{
	CViolation(DMibStaticStorage char const *_pFile) : mp_pFile(_pFile) // C: into a member declared so
	{
	}
	DMibStaticStorage char const *mp_pFile = nullptr;
};
struct CNotStatic
{
	CNotStatic(DMibStaticStorage char const *_pFile) : mp_pFile(_pFile) // W: a member not declared so keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:62: warning: '_pFile' is given by pointer to const, which callers trust not to be kept beyond the {{.*}}
	{
	}
	char const *mp_pFile = nullptr;
};
DMibStaticStorage char const *fg_Name(DMibStaticStorage char const *_pFile) { return _pFile; } // C: returned from a function whose result is declared so
char const *fg_Returned(DMibStaticStorage char const *_pFile) { return _pFile; } // W: returned from a function that doesn't say so
// CHECK-MESSAGES: :[[@LINE-1]]:72: warning: '_pFile' is given by pointer to const, which callers trust not to be kept beyond the {{.*}}
template <typename tf_CType>
void fg_FormatAny(tf_CType &&_Value);
void fg_FormatConst(char const *const &_pValue);
void fg_FormatByValue(char const *_pValue);
void fg_Report(DMibStaticStorage char const *_pFile)
{
	fg_FormatConst(_pFile); // C: reads it
	fg_FormatByValue(_pFile); // C
	fg_FormatAny(_pFile); // W: a forwarding reference may change the pointer
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: '_pFile' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
}
DMibDropsAnnotation void *fg_Identity(void (*_pFunction)(char const *));
void (*g_pCarried)(DMibStaticStorage char const *) = &fg_Report; // C: the pointer's own parameter carries it
void (*g_pLost)(char const *) = &fg_Report; // W: lost at the conversion
// CHECK-MESSAGES: :[[@LINE-1]]:34: warning: a pointer to 'fg_Report', which has a parameter declared to point to what has static {{.*}}
void fg_UseIdentity() { fg_Identity(&fg_Report); } // C: the explicit drop
struct CTable
{
	void (*m_pCarried)(DMibStaticStorage char const *);
	void (*m_pLost)(char const *);
};
CTable g_Table = {&fg_Report, &fg_Report}; // C for the first, W for the second
// CHECK-MESSAGES: :[[@LINE-1]]:32: warning: a pointer to 'fg_Report', which has a parameter declared to point to what has static {{.*}}
void fg_CallThrough(void (*_pCarried)(DMibStaticStorage char const *), void (*_pPlain)(char const *), DMibStaticStorage char const *_pStatic, char const *_pOther)
{
	_pCarried(_pStatic); // C
	_pCarried(nullptr); // C
	_pCarried(_pOther); // W: what isn't verified to be static
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: '' is declared to point to what has static storage duration (DMibStaticStorage), but {{.*}}
	_pPlain(_pOther); // C: no declaration to hold it to
}
void *fg_Alloc(void *_pModule, unsigned long &_Size, DMibStaticStorage char const *_pFile, long _Line);
void *fg_AllocNulled(void *_pModule, unsigned long &_Size, char const *_pFile, long _Line)
{
	_pFile = nullptr; // zeroed: a module's literals end when it is unloaded
	return fg_Alloc(_pModule, _Size, _pFile, _Line); // C: the only value that reaches it is null
}
void *fg_AllocMaybe(void *_pModule, unsigned long &_Size, char const *_pFile, long _Line, bool _bClear)
{
	if (_bClear)
		_pFile = nullptr;
	return fg_Alloc(_pModule, _Size, _pFile, _Line); // W: not null on every path
// CHECK-MESSAGES: :[[@LINE-1]]:35: warning: '_pFile' is declared to point to what has static storage duration (DMibStaticStorage){{.*}}
}

// A pointer to a function (or a lambda converted to one) with a DMibStaticStorage parameter is clean in a DESIGNATED initializer
// or a positional one, assigned, or converted, to a member whose declarator declares the parameter so; to one that doesn't, W.
// A static parameter stored into a member declared DMibStaticStorage of ANOTHER object (through a pointer parameter, or a
// pointer made from raw memory) is no keep either; into one that isn't, W.
void *fs_AllocDebug(unsigned long _Size, DMibStaticStorage char const *_pFile);
struct CAllocTable
{
	void *(*m_fAllocDebug)(unsigned long _Size, DMibStaticStorage char const *_pFile);
	void *(*m_fAllocPlain)(unsigned long _Size, char const *_pFile);
};
CAllocTable g_Designated = {.m_fAllocDebug = &fs_AllocDebug}; // C: a designated initializer of a member that declares the parameter
CAllocTable g_DesignatedPlain = {.m_fAllocPlain = &fs_AllocDebug}; // W: a member that doesn't
// CHECK-MESSAGES: :[[@LINE-1]]:52: warning: a pointer to 'fs_AllocDebug', which has a parameter declared to point to what has sta{{.*}}
void fg_AssignAlloc(CAllocTable &o_Table)
{
	o_Table.m_fAllocDebug = &fs_AllocDebug; // C
	o_Table.m_fAllocDebug = [](unsigned long _Size, DMibStaticStorage char const *_pFile) -> void * { return fs_AllocDebug(_Size, _pFile); }; // C: a lambda declared the same, converted
	o_Table.m_fAllocPlain = [](unsigned long _Size, DMibStaticStorage char const *_pFile) -> void * { return fs_AllocDebug(_Size, _pFile); }; // W: converted to a pointer that doesn't declare it
// CHECK-MESSAGES: :[[@LINE-1]]:26: warning: a pointer to the lambda's call operator, which has a parameter declared DMibStaticSto{{.*}}
}
struct CPreBlock
{
	DMibStaticStorage char const *m_pFile = nullptr;
	char const *m_pPlain = nullptr;
};
void fg_StoreThrough(unsigned char *_pMemory, DMibStaticStorage char const *_pFile)
{
	CPreBlock *pPreBlock = (CPreBlock *)(_pMemory + 16);
	pPreBlock->m_pFile = _pFile; // C: a member declared so of an object made from raw memory
	pPreBlock->m_pPlain = _pFile; // W: a member that isn't
// CHECK-MESSAGES: :[[@LINE-1]]:24: warning: '_pFile' is given by pointer to const, which callers trust not to be kept beyond the {{.*}}
}
void fg_StoreDirect(CPreBlock *_pBlock, DMibStaticStorage char const *_pFile)
{
	_pBlock->m_pFile = _pFile; // C: through a pointer parameter
}
