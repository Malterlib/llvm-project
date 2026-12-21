#pragma once
#pragma GCC system_header

// A template of a system header that only uses its template argument: its body isn't judged.
template <auto t_pValue> constexpr auto fg_SystemValue() { return t_pValue; }
