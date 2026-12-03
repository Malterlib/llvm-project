// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-cast-away-const %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true, malterlib-cast-away-const.ReadOnlyDeclarations: 'z_stream::next_in;TAnonymous::m_pData;NLibrary::TAlias::m_pData;TTwice::m_pData;TMethods::f_Read:0;NMissing::TNone::m_pData'}}" -- -I %S/Inputs

// Decision 14 (CONTRACTS §2.12): an option entry may name the record through
// a typedef or an alias (`z_stream::next_in`); it is resolved to the
// declaration it names.
#include "malterlib-cast-away-const.h"

extern "C"
{
	typedef struct z_stream_s { unsigned char *next_in; unsigned char *next_out; } z_stream;
	typedef struct { void *m_pData; } TAnonymous;
}
namespace NLibrary
{
	struct CRecord { void *m_pData; };
	using TAlias = CRecord;
}
typedef struct STwice_s { void *m_pData; } TTwiceFirst;
typedef TTwiceFirst TTwice;
struct CMethods { void f_Read(char *_pData); };
typedef CMethods TMethods;
struct CDecoy { unsigned char *next_in; void *m_pData; };
namespace NMissing { struct CNone { void *m_pData; }; }

void fg_Typedefs(unsigned char const *_pIn, void const *_pData, char const *_pChars)
{
	z_stream Stream;
	Stream.next_in = (unsigned char *)_pIn; // C listed through its typedef
	z_stream_s *pStream = &Stream;
	pStream->next_in = (unsigned char *)_pIn; // C the record the typedef names
	Stream.next_out = (unsigned char *)_pIn; // W another field of the record
// CHECK-MESSAGES: :[[@LINE-1]]:20: warning: const is taken away here from what '_pIn' points to, which its callers may give as const; declare '_pIn' DMibCastsAwayConst so that they give only wha{{.*}}
	z_stream Braced{(unsigned char *)_pIn, nullptr}; // C in braces too
	TAnonymous Anonymous;
	Anonymous.m_pData = (void *)_pData; // C the typedef of an anonymous struct
	NLibrary::CRecord Record;
	Record.m_pData = (void *)_pData; // C an alias in a namespace
	TTwiceFirst Twice;
	Twice.m_pData = (void *)_pData; // C a typedef of a typedef
	TMethods Methods;
	Methods.f_Read((char *)_pChars); // C a member function's parameter through a typedef
	CDecoy Decoy;
	Decoy.next_in = (unsigned char *)_pIn; // W a field of the same name in another record
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: const is taken away here from what '_pIn' points to, which its callers may give as const; declare '_pIn' DMibCastsAwayConst so that they give only wha{{.*}}
	Decoy.m_pData = (void *)_pData; // W
// CHECK-MESSAGES: :[[@LINE-1]]:18: warning: const is taken away here from what '_pData' points to, which its callers may give as const; declare '_pData' DMibCastsAwayConst so that they give only{{.*}}
	NMissing::CNone None;
	None.m_pData = (void *)_pData; // W the entry's qualifier names nothing
// CHECK-MESSAGES: :[[@LINE-1]]:17: warning: const is taken away here from what '_pData' points to, which its callers may give as const; declare '_pData' DMibCastsAwayConst so that they give only{{.*}}
	(void)Braced, (void)pStream;
}
