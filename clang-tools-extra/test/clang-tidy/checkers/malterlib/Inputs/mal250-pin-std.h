#pragma once
#pragma GCC system_header

// The standard library's functions the pin tests name, as in a system header, whose bodies aren't judged: the destroy and
// construct family, launder, the atomic pointer.
inline void *operator new(decltype(sizeof(0)), void *_pWhere) noexcept { return _pWhere; }
namespace std
{
	template <typename t_CType> constexpr t_CType *addressof(t_CType &_Value) noexcept { return __builtin_addressof(_Value); }
	template <typename t_CType> constexpr t_CType *launder(t_CType *_p) noexcept { return __builtin_launder(_p); }
	template <typename t_CType> t_CType *start_lifetime_as(void *_p) noexcept { return static_cast<t_CType *>(_p); }
	template <typename t_CType> void destroy_at(t_CType *_p) { _p->~t_CType(); }
	template <typename t_CType, typename ...tp_CArgs> t_CType *construct_at(t_CType *_p, tp_CArgs &&...p_Args) { return ::new ((void *)_p) t_CType(static_cast<tp_CArgs &&>(p_Args)...); }
	template <typename t_CIterator> void destroy(t_CIterator _First, t_CIterator _Last) { for (; _First != _Last; ++_First) std::destroy_at(std::addressof(*_First)); }
	template <typename t_CIterator, typename t_CSize> t_CIterator destroy_n(t_CIterator _First, t_CSize _n) { for (; _n > 0; ++_First, --_n) std::destroy_at(std::addressof(*_First)); return _First; }
	namespace ranges
	{
		struct CDestroyAt { template <typename t_CType> void operator () (t_CType *_p) const { _p->~t_CType(); } };
		struct CDestroy { template <typename t_CIterator> void operator () (t_CIterator _First, t_CIterator _Last) const { std::destroy(_First, _Last); } };
		struct CDestroyN { template <typename t_CIterator> void operator () (t_CIterator _First, long _n) const { std::destroy_n(_First, _n); } };
		struct CConstructAt { template <typename t_CType, typename ...tp_CArgs> t_CType *operator () (t_CType *_p, tp_CArgs &&...p_Args) const { return ::new ((void *)_p) t_CType(static_cast<tp_CArgs &&>(p_Args)...); } };
		inline constexpr CDestroyAt destroy_at{};
		inline constexpr CDestroy destroy{};
		inline constexpr CDestroyN destroy_n{};
		inline constexpr CConstructAt construct_at{};
	}
	template <typename t_CType> struct atomic;
	template <typename t_CType> struct atomic<t_CType *>
	{
		atomic() = default;
		constexpr atomic(t_CType *_p) noexcept : m_p(_p) {}
		void store(t_CType *_p) noexcept { __atomic_store_n(&m_p, _p, 5); }
		t_CType *load() const noexcept { return __atomic_load_n(&m_p, 5); }
		t_CType *exchange(t_CType *_p) noexcept { return __atomic_exchange_n(&m_p, _p, 5); }
		t_CType *m_p = nullptr;
	};
}
