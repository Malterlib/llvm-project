#pragma clang system_header
#pragma once

// Code the checks never verify (a system header), with bodies: what it is given keeps no annotation.
namespace NA91
{
	template <typename t_CObject>
	void fg_SystemVisit(t_CObject &_Object)
	{
		(void)_Object;
	}
}
