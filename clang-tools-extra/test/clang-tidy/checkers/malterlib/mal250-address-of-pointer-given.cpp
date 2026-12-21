// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// The address of a local POINTER given to a pointer to a pointer parameter of a function (an external C function that fills or
// makes one: `pExtension = fg_CreateExtension(&pExtension, nID)`) comes back, as a result of the pointer's own type, as a
// pointer of that type: what the local holds or another one, never the address of the local, which is of another type. A
// result of another type (a pointer to the pointer) still designates the local. W: reported, C: clean.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
extern "C"
{
	struct CExtension;
	CExtension *fg_CreateExtension(CExtension **_ppExtension, int _nID);
	CExtension **fg_SlotOfExtension(CExtension **_ppExtension);
}
struct CMaker
{
	CExtension *f_Make(CExtension **_ppExtension, int _nID);
};
CExtension *fg_Make(int _nID)
{
	CExtension *pExtension = nullptr;
	pExtension = fg_CreateExtension(&pExtension, _nID);
	return pExtension; // C: a pointer of the slot's own type, not the slot
}
CExtension *fg_MakeMember(CMaker &_Maker, int _nID)
{
	CExtension *pExtension = nullptr;
	pExtension = _Maker.f_Make(&pExtension, _nID);
	return pExtension; // C
}
CExtension **fg_Slot()
{
	CExtension *pExtension = nullptr;
	return fg_SlotOfExtension(&pExtension); // W: a pointer to the pointer may be the local's address
// CHECK-MESSAGES: :[[@LINE-1]]:9: warning: 'pExtension' ends with its scope, but a view of it (its address, a reference to it or{{.*}}
}
