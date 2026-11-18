// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 319 review finding P1-61 (lines marked // W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NL
{
	template <typename t_CData>
	struct TCLinkedList
	{
		struct CIterator
		{
			t_CData &operator * () const;
			explicit operator bool () const;
			void f_Next() { ++m_pCurrent; }
			void f_Prev() { --m_pCurrent; }
			void f_Remove();
			t_CData *m_pCurrent = nullptr;
		};
		struct CIteratorConst
		{
			t_CData const &operator * () const;
			explicit operator bool () const;
			void f_Next() { ++m_pCurrent; }
			void f_Prev() { --m_pCurrent; }
			t_CData const *m_pCurrent = nullptr;
		};
		CIterator f_GetIterator();
		CIteratorConst f_GetIterator() const;
	};
}
struct CA : CActor
{
	int f_Next()
	{
		auto it = mp_List.f_GetIterator();
		it.f_Next(); // W (RULES section 0: a non-const member function of a handle without a const twin is a change, whatever its body)
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
		it.f_Prev(); // C
		return *it;
	}
	void f_Remove()
	{
		auto it = mp_List.f_GetIterator();
		it.f_Remove(); // W control
// CHECK-MESSAGES: :[[@LINE-1]]:3: warning: 'mp_List' is declared to change only while its object is mad{{.*}}
	}
	DMibSetInConstructor NL::TCLinkedList<int> mp_List;
};
