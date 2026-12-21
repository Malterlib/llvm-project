// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A pointer result of an undeclared call is not a view of an integer, bool or enumeration given by REFERENCE (an in/out size,
// a status, a flag) unless the result's type could point to that value: DECIDED BY THE DECLARED TYPES, a pointer to the
// integer's own type may be its address (`unsigned long *` of an `unsigned long &`), a `void *`, a `char *` or a pointer to
// anything else is memory, not the integer. A call declared to give the argument back decides first; an integer given by
// pointer, or what can carry a view, is judged as before. W: reported, C: clean.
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
		m_pData = fg_Resize(m_pData, Len); // C: memory, not the size
	}
	void f_Name(char const *_pName)
	{
		int Status = 0;
		m_pName = fg_Demangle(_pName, Status); // C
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
