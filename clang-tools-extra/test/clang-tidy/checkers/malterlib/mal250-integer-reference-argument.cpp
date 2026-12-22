// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A pointer result of an undeclared call is not a view of an integer, bool or enumeration given by REFERENCE or by pointer
// (an in/out size, a status, a flag) when it points to ANOTHER object type that can't be that integer nor carry a pointer
// to it: DECIDED BY THE DECLARED TYPES. A `void *`, a `char *`, a byte pointer, a pointer to the integer's own type up to
// signedness, a class that holds such a pointer or a type-erased callable, and a class that can't be told may well be it.
// A call declared to give the argument back decides first; what can carry a view is judged as before. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
enum class EStatus { Ok };
void *fg_Resize(void *_pMemory, unsigned long &_Size);
char *fg_Demangle(char const *_pName, int &_Status);
int *fg_Next(bool &_bExact);
EStatus *fg_Statuses(EStatus &_Status);
unsigned long *fg_SameType(unsigned long &_Size);
int *fg_ByPointer(int *_pValue);
struct CHolder
{
	void *m_pData = nullptr;
	char *m_pName = nullptr;
	int *m_pNext = nullptr;
	EStatus *m_pStatus = nullptr;
	unsigned long *m_pSize = nullptr;
	int *m_pValue = nullptr;
	void f_Grow(unsigned long _New)
	{
		unsigned long Len = _New * 2;
		m_pData = fg_Resize(m_pData, Len); // W: a `void *` result may be the size's address
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Len' ends with its scope, but a view of it (its address, a reference to it or to a p{{.*}}
	}
	void f_Name(char const *_pName)
	{
		int Status = 0;
		m_pName = fg_Demangle(_pName, Status); // W: a `char *` result may be its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Status' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	}
	void f_Search()
	{
		bool bExact = false;
		m_pNext = fg_Next(bExact); // C
	}
	void f_Statuses()
	{
		EStatus Status = EStatus::Ok;
		m_pStatus = fg_Statuses(Status); // W: a pointer to the enumeration's own type may be its address
// CHECK-MESSAGES: :[[@LINE-1]]:15: warning: 'Status' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	}
	void f_SameType()
	{
		unsigned long Size = 1;
		m_pSize = fg_SameType(Size); // W: a pointer to the integer's own type may be its address
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Size' ends with its scope, but a view of it (its address, a reference to it or to a {{.*}}
	}
	void f_ByPointer()
	{
		int Value = 1;
		m_pValue = fg_ByPointer(&Value); // W: given by pointer: judged as before
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'Value' ends with its scope, but a view of it (its address, a reference to it or to a{{.*}}
	}
};

// The same by POINTER, the out parameter form (`&Status`, `int *o_pExact`): of an integer, bool or enumeration (not a buffer of
// characters or bytes) a result whose pointee is another type is not its address.
char *fg_DemangleOut(char const *_pName, char *, char *, int *o_pStatus);
struct CNodeP { CNodeP *m_pNext; int m_Key; };
CNodeP *fg_NodeSearch(int _Key, int *o_pExact);
unsigned char *fg_BufferOf(char *_pBuffer);
struct CHolderOut
{
	char *m_pName = nullptr;
	CNodeP *m_pNode = nullptr;
	unsigned char *m_pBytes = nullptr;
	int *m_pValue = nullptr;
	void f_Demangle(char const *_pName)
	{
		int Status = 1;
		m_pName = fg_DemangleOut(_pName, nullptr, nullptr, &Status); // W: a `char *` result may be its bytes
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'Status' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	}
	void f_Search(int _Key)
	{
		int bExact;
		m_pNode = fg_NodeSearch(_Key, &bExact); // C
	}
	void f_Buffer()
	{
		char Buffer[8] = {};
		m_pBytes = fg_BufferOf(Buffer); // W: a buffer of characters: the result may point into it
// CHECK-MESSAGES: :[[@LINE-1]]:14: warning: 'Buffer' ends with its scope, but a view of it (its address, a reference to it or to {{.*}}
	}
};

// Each kind of result type that may be the integer or carry its address, by pointer and by reference, and one that can't.
namespace std { enum class byte : unsigned char {}; }
struct CCarries { int *m_p; };
struct CErased { void operator()() const; };
struct CUntold;
struct CFoo { int m_V; CFoo *m_pNext; };
void *fP_Void(int *_p);
char *fP_Char(int *_p);
signed char *fP_Signed(int *_p);
unsigned char *fP_Unsigned(int *_p);
char8_t *fP_Char8(int *_p);
std::byte *fP_Byte(int *_p);
unsigned int *fP_SameUnsigned(int *_p);
CCarries *fP_Carries(int *_p);
CErased *fP_Erased(int *_p);
CUntold *fP_Untold(int *_p);
CFoo *fP_Other(int *_p);
void *fR_Void(int &_r);
char *fR_Char(int &_r);
signed char *fR_Signed(int &_r);
unsigned char *fR_Unsigned(int &_r);
char8_t *fR_Char8(int &_r);
std::byte *fR_Byte(int &_r);
unsigned int *fR_SameUnsigned(int &_r);
CCarries *fR_Carries(int &_r);
CErased *fR_Erased(int &_r);
CUntold *fR_Untold(int &_r);
CFoo *fR_Other(int &_r);
void const *fR_ConstReference(int const &_r);
char const *fR_CharOfReference(int &_r);
inline void const *g_pKeptConst = nullptr;
inline void *g_pKeptVoid = nullptr;
inline char *g_pKeptChar = nullptr;
inline signed char *g_pKeptSigned = nullptr;
inline unsigned char *g_pKeptUnsigned = nullptr;
inline char8_t *g_pKeptChar8 = nullptr;
inline std::byte *g_pKeptByte = nullptr;
inline unsigned int *g_pKeptSame = nullptr;
inline CCarries *g_pKeptCarries = nullptr;
inline CErased *g_pKeptErased = nullptr;
inline CUntold *g_pKeptUntold = nullptr;
inline CFoo *g_pKeptOther = nullptr;
inline char const *g_pKeptCharConst = nullptr;
void a15() { int x = 1; g_pKeptVoid = fP_Void(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p1() { int x = 1; g_pKeptChar = fP_Char(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p2() { int x = 1; g_pKeptSigned = fP_Signed(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p3() { int x = 1; g_pKeptUnsigned = fP_Unsigned(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p4() { int x = 1; g_pKeptChar8 = fP_Char8(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p5() { int x = 1; g_pKeptByte = fP_Byte(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p6() { int x = 1; g_pKeptSame = fP_SameUnsigned(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p7() { int x = 1; g_pKeptCarries = fP_Carries(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p8() { int x = 1; g_pKeptErased = fP_Erased(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void p9() { int x = 1; g_pKeptUntold = fP_Untold(&x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void pc() { int x = 1; g_pKeptOther = fP_Other(&x); } // C another object type
void r0() { int x = 1; g_pKeptVoid = fR_Void(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r1() { int x = 1; g_pKeptChar = fR_Char(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r2() { int x = 1; g_pKeptSigned = fR_Signed(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r3() { int x = 1; g_pKeptUnsigned = fR_Unsigned(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:42: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r4() { int x = 1; g_pKeptChar8 = fR_Char8(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r5() { int x = 1; g_pKeptByte = fR_Byte(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r6() { int x = 1; g_pKeptSame = fR_SameUnsigned(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:38: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r7() { int x = 1; g_pKeptCarries = fR_Carries(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:41: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r8() { int x = 1; g_pKeptErased = fR_Erased(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void r9() { int x = 1; g_pKeptUntold = fR_Untold(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
void rc() { int x = 1; g_pKeptOther = fR_Other(x); } // C another object type
void rk() { int x = 1; g_pKeptConst = fR_ConstReference(x); } // C by reference to const: only by declaration
void rh() { int x = 1; g_pKeptCharConst = fR_CharOfReference(x); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:43: warning: 'x' ends with its scope, but a view of it (its address, a reference to it or to a par{{.*}}
