// Templates of a system header, whose bodies no check verifies (mal250-e8-view-in-template-argument.cpp).
#pragma once
template <auto V> constexpr auto fg_SystemValue() { return V; }
template <auto &t_r> constexpr auto &fg_SystemReference() { return t_r; }
template <auto... tp_V> void fg_SystemPack() {}
template <auto V> struct TCSystemBox
{
	static constexpr auto mc_Value = V;
	decltype(V) f_Get() const { return V; }
};
template <auto V> inline constexpr auto gc_SystemValue = V;
template <auto V> using TCSystemAlias = TCSystemBox<V>;
template <typename T> T *fg_SystemIdentity(T *_p) { return _p; }
struct CSystemTool { template <auto V> auto f_Value() const { return V; } };
