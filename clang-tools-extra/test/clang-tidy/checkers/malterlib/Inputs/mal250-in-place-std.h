#pragma once
#pragma GCC system_header

// The standard library's functions of InPlaceCallees as in a system header, whose bodies aren't judged.
namespace std
{
	template <typename tf_F, typename ...tfp_C> decltype(auto) invoke(tf_F &&_f, tfp_C &&...p_Arguments)
	{
		return static_cast<tf_F &&>(_f)(static_cast<tfp_C &&>(p_Arguments)...);
	}
	template <typename tf_CIterator, typename tf_F> tf_F for_each(tf_CIterator _First, tf_CIterator _Last, tf_F _f)
	{
		for (; _First != _Last; ++_First)
			_f(*_First);
		return _f;
	}
}
