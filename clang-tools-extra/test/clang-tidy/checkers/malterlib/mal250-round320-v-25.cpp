// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// Round 320 review finding R320-25: a defaulted move that copies the field. (lines marked // W must warn, // C must stay clean)
#include "malterlib-actor-phase.h"
struct CCopyOnly { CCopyOnly(); CCopyOnly(CCopyOnly const &); };
struct CArrayHolder { DMibSetInConstructor CCopyOnly m_Elements[2]; };
struct CCopyCtorMoveAssign
{
	CCopyCtorMoveAssign();
	CCopyCtorMoveAssign(CCopyCtorMoveAssign const &);
	CCopyCtorMoveAssign &operator = (CCopyCtorMoveAssign &&);
};
struct CFieldHolder { DMibSetInConstructor CCopyCtorMoveAssign m_F; };
struct CMovable { CMovable(); CMovable(CMovable &&); CMovable(CMovable const &); };
struct CInnerConst { CMovable const m_C; };
struct CConstHolder { DMibSetInConstructor CInnerConst m_N; };
struct CRealMove { DMibSetInConstructor CMovable m_M; };
void fg_A(CArrayHolder &x) { CArrayHolder Taken(static_cast<CArrayHolder &&>(x)); (void)Taken; } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path) (intended: a defaulted move moves every member that isn't trivially copyable)
void fg_B(CFieldHolder &x) { CFieldHolder Taken(static_cast<CFieldHolder &&>(x)); (void)Taken; } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path) (intended: a defaulted move moves every member that isn't trivially copyable)
void fg_C(CConstHolder &x) { CConstHolder Taken(static_cast<CConstHolder &&>(x)); (void)Taken; } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path) (intended: a defaulted move moves every member that isn't trivially copyable)
void fg_D(CRealMove &x) { CRealMove Taken(static_cast<CRealMove &&>(x)); (void)Taken; } // C (round 325: the holder rules are removed; the class rule of B; a DMibSetInConstructor member credited only on a fixed path)
