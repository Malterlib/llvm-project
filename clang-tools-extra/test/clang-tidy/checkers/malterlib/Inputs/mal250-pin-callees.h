#pragma once
#pragma GCC system_header

// The standard library's functions that run a callable in place, as in a system header, whose bodies aren't judged.
namespace std
{
	template <typename t_CType> struct CTuple1 { t_CType m_Value; };
	template <typename tf_F, typename ...tfp_CArgs> decltype(auto) invoke(tf_F &&_f, tfp_CArgs &&...p_Args) { return static_cast<tf_F &&>(_f)(static_cast<tfp_CArgs &&>(p_Args)...); }
	template <typename tf_CResult, typename tf_F, typename ...tfp_CArgs> tf_CResult invoke_r(tf_F &&_f, tfp_CArgs &&...p_Args) { return static_cast<tf_F &&>(_f)(static_cast<tfp_CArgs &&>(p_Args)...); }
	template <typename tf_F, typename tf_CType> decltype(auto) apply(tf_F &&_f, CTuple1<tf_CType> const &_Tuple) { return static_cast<tf_F &&>(_f)(_Tuple.m_Value); }
	template <typename tf_F, typename tf_CVariant> decltype(auto) visit(tf_F &&_f, tf_CVariant &&_Variant) { return static_cast<tf_F &&>(_f)(static_cast<tf_CVariant &&>(_Variant)); }
	template <typename tf_CIterator, typename tf_F> tf_F for_each(tf_CIterator _First, tf_CIterator _Last, tf_F _f) { for (; _First != _Last; ++_First) _f(*_First); return _f; }
}
