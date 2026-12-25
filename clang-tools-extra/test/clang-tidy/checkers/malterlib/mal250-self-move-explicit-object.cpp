// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-self-move %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// malterlib-self-move: an assignment operator with an explicit object parameter: its second parameter takes the source.

namespace NMib { template <typename T> T &&fg_Move(T &_v) noexcept { return static_cast<T &&>(_v); } }
using namespace NMib;
struct CX { CX(); CX(CX &&); CX &operator = (this CX &_Self, CX &&_o); ~CX(); int *m_p; };
void t05(CX _a, CX _b) { _a = fg_Move(_a); _a = fg_Move(_b); _a.operator = (fg_Move(_a)); } // W C W
// CHECK-MESSAGES: :[[@LINE-1]]:31: warning: '_a' is moved into itself
// CHECK-MESSAGES: :[[@LINE-2]]:77: warning: '_a' is moved into itself
