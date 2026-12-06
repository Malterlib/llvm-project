// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 335, stable finding 2: the default-argument rule applies once,
// before list A's object, pointer and handle cases divide (lines marked //
// W must warn, // C must stay clean).
#include "malterlib-actor-phase.h"
namespace NT
{
	template <typename T> struct TCVector
	{
		struct CIterator { T &operator * () const; CIterator &operator ++ (); bool operator != (CIterator const &) const; };
		struct CConstIterator { T const &operator * () const; CConstIterator &operator ++ (); bool operator != (CConstIterator const &) const; };
		using iterator = CIterator;
		CIterator begin(); CConstIterator begin() const;
		CIterator end(); CConstIterator end() const;
		T &operator [] (int); T const &operator [] (int) const;
	};
}
struct CA { DMibSetInConstructor NT::TCVector<int> m_Vec; };
extern CA g_A;
void fg_Write(NT::TCVector<int>::CIterator _It = g_A.m_Vec.begin()); // W (not reported by 023bd083b264) a handle that can write
// CHECK-MESSAGES: :[[@LINE-1]]:50: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
void fg_WriteBody(NT::TCVector<int>::CIterator _It = g_A.m_Vec.begin()) { *_It = 5; } // W (not reported by 023bd083b264)
// CHECK-MESSAGES: :[[@LINE-1]]:54: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
void fg_Control(NT::TCVector<int>::CIterator _It);
void fg_Read(NT::TCVector<int>::CConstIterator _It = static_cast<NT::TCVector<int> const &>(g_A.m_Vec).begin()); // C
void fg_Call()
{
	fg_Control(g_A.m_Vec.begin()); // W
// CHECK-MESSAGES: :[[@LINE-1]]:13: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is changed h{{.*}}
}
void fg_Ptr(int *_p = &g_A.m_Vec[0]); // W
// CHECK-MESSAGES: :[[@LINE-1]]:23: warning: 'm_Vec' is declared to change only while its object is made (DMibSetInConstructor), but is{{.*}}
