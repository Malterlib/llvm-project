#pragma once
#pragma clang system_header

// The standard library's `std::as_const`, `std::addressof`, `std::launder`,
// and the C library's functions the option lists name.
namespace std
{
	template <typename T>
	constexpr T const &as_const(T &_Value) noexcept
	{
		return _Value;
	}
	template <typename T>
	constexpr T *addressof(T &_Value) noexcept
	{
		return __builtin_addressof(_Value);
	}
	template <typename T>
	void swap(T &_Left, T &_Right) noexcept;
	template <typename To, typename From>
	constexpr To bit_cast(From const &_From) noexcept
	{
		return __builtin_bit_cast(To, _From);
	}
}

extern "C"
{
	char *strchr(char const *_pString, int _Char);
	char *strstr(char const *_pString, char const *_pFind);
	long strtol(char const *_pString, char **_ppEnd, int _Base);
	void *memcpy(void *_pDestination, void const *_pSource, unsigned long _Size);
	int execv(char const *_pPath, char *const *_pArguments);
	int fcntl(int _File, int _Command, ...);
	int printf(char const *_pFormat, ...) __attribute__((format(printf, 1, 2)));
	struct iovec
	{
		void *iov_base;
		unsigned long iov_len;
	};
}

