#pragma once
#include "malterlib-concurrency.h"
namespace std
{
	template <typename t_CValue>
	struct vector
	{
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue *begin();
		t_CValue *end();
		t_CValue const *begin() const;
		t_CValue const *end() const;
		t_CValue *data();
		t_CValue const *data() const;
		void clear();
	};
}
namespace NT
{
	template <typename t_CValue>
	struct TCVector
	{
		t_CValue &operator [] (unsigned long _Index);
		t_CValue const &operator [] (unsigned long _Index) const;
		t_CValue *begin();
		t_CValue *end();
		t_CValue const *begin() const;
		t_CValue const *end() const;
		t_CValue *data();
		t_CValue const *data() const;
		void f_Clear();
	};
}
using NT::TCVector;
TCFuture<int> fg_Suspend();
