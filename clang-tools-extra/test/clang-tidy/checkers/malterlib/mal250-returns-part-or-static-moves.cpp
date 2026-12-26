// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-self-move %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: false}}" -- -fblocks -I %S/Inputs
// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-self-move %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -fblocks -I %S/Inputs

// malterlib-self-move, through a function declared DMibReturnsPartOrStatic(): what it gives can be a part of what the target owns, which the
// assignment ends before it reads the source (R410 (b)), as with DMibReturnsPart(). W: reported; C: clean.
#include "malterlib-actor-phase.h"
namespace NMib {
template <typename T> T &&fg_Move(T &_v) noexcept { return static_cast<T &&>(_v); }
namespace NStorage {
template <typename T> struct TCUniquePointer { TCUniquePointer(); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); ~TCUniquePointer(); T *operator -> () const; T &operator * () const; T *f_Get() const; T *m_p; };
}
}
using namespace NMib; struct CN; using CUp = NMib::NStorage::TCUniquePointer<CN>; struct CN { CUp m_pNext; DMibReturnsPart() CUp &f_NextP(); DMibReturnsPartOrStatic() CUp &f_NextE(); };
CUp &fg_NextP(DMibReturnsPart() CN &_n); CUp &fg_NextE(DMibReturnsPartOrStatic() CN &_n);
void a01(CUp _p) { _p = fg_Move(fg_NextP(*_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns, which the assignment ends before it reads the source; move the source to a local first, and assign that
void a02(CUp _p) { _p = fg_Move(fg_NextE(*_p)); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns, which the assignment ends before it reads the source; move the source to a local first, and assign that
void a03(CUp _p, CUp _q) { _p = fg_Move(fg_NextP(*_q)); } // C
void a04(CUp _p, CUp _q) { _p = fg_Move(fg_NextE(*_q)); } // C
void a05(CUp _p) { _p = fg_Move(_p->f_NextP()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns, which the assignment ends before it reads the source; move the source to a local first, and assign that
void a06(CUp _p) { _p = fg_Move(_p->f_NextE()); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:25: warning: the source of this move is in what '_p' owns, which the assignment ends before it reads the source; move the source to a local first, and assign that
