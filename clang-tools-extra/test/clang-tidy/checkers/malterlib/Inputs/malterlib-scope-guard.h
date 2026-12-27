// The framework's scope guard (Malterlib_Core_OnScopeExit.h), as it is written there with its words. With GUARD_DECLARED none of its bodies is here.
#ifndef MALTERLIB_SCOPE_GUARD_H
#define MALTERLIB_SCOPE_GUARD_H
#include "malterlib-actor-phase.h"
namespace NGuard
{
	template <typename t_CType> struct TCStored { using CType = t_CType; };
	template <typename t_CType> struct TCStored<t_CType &> { using CType = t_CType; };

	template <typename t_FOnExitFunctor, bool t_bNoExcept = true>
	struct [[nodiscard]] DMibKeepsContentWithin DMibEndRunsContent TCOnScopeExit
	{
		TCOnScopeExit(TCOnScopeExit const &_Other) = delete;
		TCOnScopeExit(t_FOnExitFunctor const &_fOnExitFunctor) = delete;
		TCOnScopeExit(t_FOnExitFunctor &&_fOnExitFunctor);
		TCOnScopeExit(TCOnScopeExit &&_Other);
		~TCOnScopeExit() noexcept(t_bNoExcept);
		TCOnScopeExit operator = (TCOnScopeExit const &_Other) = delete;
		TCOnScopeExit &operator = (TCOnScopeExit &&_Other);
		template <typename ...tfp_CParam> void operator () (tfp_CParam && ...p_Params);
		void f_Clear();
		bool f_IsValid() const;

	private:
		t_FOnExitFunctor mp_fOnExitFunctor;
		DMibTellsContentHeld bool mp_bIsValid;
	};

	struct COnScopeExitHelper
	{
		template <typename tf_FOnExitFunctor>
		TCOnScopeExit<typename TCStored<tf_FOnExitFunctor>::CType> operator / (DMibResultHoldsCopyOfArgument tf_FOnExitFunctor &&_fOnExitFunctor) const;
	};
	extern COnScopeExitHelper const &g_OnScopeExit;

	template <typename tf_FOnExitFunctor>
	TCOnScopeExit<typename TCStored<tf_FOnExitFunctor>::CType> fg_OnScopeExit(DMibResultHoldsCopyOfArgument tf_FOnExitFunctor &&_fOnExitFunctor);

#ifndef GUARD_DECLARED
	template <typename t_FOnExitFunctor, bool t_bNoExcept>
	TCOnScopeExit<t_FOnExitFunctor, t_bNoExcept>::TCOnScopeExit(t_FOnExitFunctor &&_fOnExitFunctor)
		: mp_fOnExitFunctor(NMib::fg_Move(_fOnExitFunctor))
		, mp_bIsValid(true)
	{
	}

	template <typename t_FOnExitFunctor, bool t_bNoExcept>
	TCOnScopeExit<t_FOnExitFunctor, t_bNoExcept>::TCOnScopeExit(TCOnScopeExit &&_Other)
		: mp_fOnExitFunctor(NMib::fg_Move(_Other.mp_fOnExitFunctor))
		, mp_bIsValid(_Other.mp_bIsValid)
	{
		_Other.mp_bIsValid = false;
	}

	template <typename t_FOnExitFunctor, bool t_bNoExcept>
	TCOnScopeExit<t_FOnExitFunctor, t_bNoExcept> &TCOnScopeExit<t_FOnExitFunctor, t_bNoExcept>::operator = (TCOnScopeExit &&_Other)
	{
		mp_fOnExitFunctor = NMib::fg_Move(_Other.mp_fOnExitFunctor);
		mp_bIsValid = _Other.mp_bIsValid;
		_Other.mp_bIsValid = false;
		return *this;
	}

	template <typename t_FOnExitFunctor, bool t_bNoExcept>
	TCOnScopeExit<t_FOnExitFunctor, t_bNoExcept>::~TCOnScopeExit() noexcept(t_bNoExcept)
	{
		if (mp_bIsValid)
		{
			mp_bIsValid = false;
			mp_fOnExitFunctor();
		}
	}

	template <typename t_FOnExitFunctor, bool t_bNoExcept>
	template <typename ...tfp_CParam>
	void TCOnScopeExit<t_FOnExitFunctor, t_bNoExcept>::operator () (tfp_CParam && ...p_Params)
	{
		if (mp_bIsValid)
		{
			mp_bIsValid = false;
			mp_fOnExitFunctor(NMib::fg_Forward<tfp_CParam>(p_Params)...);
		}
	}

	template <typename t_FOnExitFunctor, bool t_bNoExcept>
	void TCOnScopeExit<t_FOnExitFunctor, t_bNoExcept>::f_Clear()
	{
		mp_bIsValid = false;
	}

	template <typename t_FOnExitFunctor, bool t_bNoExcept>
	bool TCOnScopeExit<t_FOnExitFunctor, t_bNoExcept>::f_IsValid() const
	{
		return mp_bIsValid;
	}

	template <typename tf_FOnExitFunctor>
	TCOnScopeExit<typename TCStored<tf_FOnExitFunctor>::CType> COnScopeExitHelper::operator / (tf_FOnExitFunctor &&_fOnExitFunctor) const
	{
		return TCOnScopeExit<typename TCStored<tf_FOnExitFunctor>::CType>(NMib::fg_Forward<tf_FOnExitFunctor>(_fOnExitFunctor));
	}

	template <typename tf_FOnExitFunctor>
	TCOnScopeExit<typename TCStored<tf_FOnExitFunctor>::CType> fg_OnScopeExit(tf_FOnExitFunctor &&_fOnExitFunctor)
	{
		return TCOnScopeExit<typename TCStored<tf_FOnExitFunctor>::CType>(NMib::fg_Forward<tf_FOnExitFunctor>(_fOnExitFunctor));
	}
#endif
}
#endif
