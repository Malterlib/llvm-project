// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-no-zero-bit-scan %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}"

// A local changed through a reference bound to it through braces of one value
// (`unsigned &Alias{_Bits}`), after a copy of it was made: the braces are the
// value they hold, as parentheses are.
using umint = decltype(sizeof(0));
int fg_GetLowestBitSetNoZero(umint _Value);
void fg_Set(unsigned &_Bits);
void fg_Read(unsigned const &_Bits);
struct CRef { unsigned &m_Bits; };
struct CHolder { CRef m_Ref; };
// Changed through a local reference bound in braces: reported.
int fg_LocalReference(unsigned _Bits) {
  const unsigned Bits = _Bits;
  unsigned &Alias{_Bits};
  Alias = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
int fg_LocalReferenceCopyList(unsigned _Bits) {
  const unsigned Bits = _Bits;
  unsigned &Alias = {_Bits};
  Alias = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
// Given in braces to a parameter by non-const reference: reported.
int fg_Argument(unsigned _Bits) {
  const unsigned Bits = _Bits;
  fg_Set({_Bits});
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
// A reference member initialized in braces of one value: reported.
int fg_ReferenceMember(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CRef Setter{{_Bits}};
  Setter.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
int fg_NestedReferenceMember(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CHolder Setter{{{_Bits}}};
  Setter.m_Ref.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
// Only read: the copy still holds what _Bits held.
int fg_ConstReference(unsigned _Bits) {
  const unsigned Bits = _Bits;
  unsigned const &Alias{_Bits};
  fg_Read({_Bits});
  if (_Bits && Alias)
    return fg_GetLowestBitSetNoZero(Bits);
  return -1;
}
// Braces that make a new value aren't a reference to it.
int fg_Copy(unsigned _Bits) {
  const unsigned Bits = _Bits;
  unsigned Other{_Bits};
  Other = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
  return -1;
}
