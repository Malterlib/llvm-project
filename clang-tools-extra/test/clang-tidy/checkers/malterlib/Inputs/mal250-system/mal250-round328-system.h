// A forwarding helper in a system header, whose body isn't verified (round
// 328, a stated limit).
#pragma once
template <typename t_CType, typename t_CArgument>
t_CType *fg_SystemMake(t_CArgument _Argument)
{
	return new t_CType(_Argument);
}
