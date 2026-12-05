// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-no-zero-bit-scan %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}"

// A local changed through a reference member of an aggregate it is bound to,
// after a copy of it was made: the members are paired with their initializers
// as the language pairs them (designators, bases first, elided braces, a
// union's one member, parentheses), not by the position written.
using umint = decltype(sizeof(0));
int fg_GetLowestBitSetNoZero(umint _Value);
unsigned g_Other;
// _Bits is changed through Setter after the copy: reported.
struct CSkip { unsigned m_Other = 0; unsigned &m_Bits; };
int fg_Designated(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CSkip Setter{.m_Bits = _Bits};
  Setter.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
struct CBase { unsigned m_X; };
struct CDerived : CBase { unsigned &m_Bits; };
int fg_Base(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CDerived Setter{{0}, _Bits};
  Setter.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
struct CInner { unsigned m_A; unsigned m_B; };
struct CElided { CInner m_In; unsigned &m_Bits; };
int fg_Elided(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CElided Setter{0, 0, _Bits};
  Setter.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
struct CRefInner { unsigned &m_Bits; };
struct CNested { unsigned m_A; CRefInner m_In; };
int fg_NestedElided(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CNested Setter{0, _Bits};
  Setter.m_In.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
int fg_NestedDesignator(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CNested Setter{.m_A = 0, .m_In.m_Bits = _Bits};
  Setter.m_In.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
struct CAnon { struct { unsigned m_A; unsigned m_B; }; unsigned &m_Bits; };
int fg_Anonymous(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CAnon Setter{0, 0, _Bits};
  Setter.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
int fg_Paren(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CSkip Setter(0, _Bits);
  Setter.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
int fg_ParenBase(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CDerived Setter(CBase{0}, _Bits);
  Setter.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
// _Bits is only read (the reference member is bound to another variable):
// not reported.
struct CRefFirst { unsigned &m_Ref = g_Other; unsigned m_Value; };
int fg_DesignatedRight(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CRefFirst Value{.m_Value = _Bits};
  (void)Value;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
  return -1;
}
struct CBase2 { unsigned m_V; };
struct CDerivedRef : CBase2 { unsigned &m_Ref; };
int fg_BaseElidedRight(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CDerivedRef Value{_Bits, g_Other};
  (void)Value;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
  return -1;
}
struct CReordered { unsigned &m_Ref; unsigned m_Value; };
int fg_ReorderedRight(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CReordered Value{.m_Ref = g_Other, .m_Value = _Bits};
  (void)Value;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
  return -1;
}
struct CRefAfterElided { CInner m_In; unsigned &m_Ref; };
int fg_ElidedRight(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CRefAfterElided Value{0, _Bits, g_Other};
  (void)Value;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
  return -1;
}
int fg_PlainRight(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CReordered Value{g_Other, _Bits};
  (void)Value;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
  return -1;
}
// Changed through it again: reported.
int fg_PlainWrong(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CReordered Value{_Bits, 0};
  Value.m_Ref = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
int fg_ArrayElided(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CRefInner Setters[2] = {g_Other, _Bits};
  Setters[1].m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
struct CHolder { union { unsigned m_Value; CRefInner m_Ref; }; };
int fg_AnonymousUnion(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CHolder Holder{.m_Ref = {_Bits}};
  Holder.m_Ref.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
// Only read: not reported.
int fg_AnonymousUnionRight(unsigned _Bits) {
  const unsigned Bits = _Bits;
  CHolder Holder{.m_Value = _Bits};
  (void)Holder;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
  return -1;
}
// Changed through it: reported.
template <class T> struct TCBox { T m_A; unsigned &m_Bits; };
template <class T> int fg_Template(unsigned _Bits) {
  const unsigned Bits = _Bits;
  TCBox<T> Setter{.m_Bits = _Bits};
  Setter.m_Bits = 1;
  if (_Bits)
    return fg_GetLowestBitSetNoZero(Bits);
// CHECK-MESSAGES: :[[@LINE-1]]:12: warning: the argument of 'fg_GetLowestBitSetNoZero' is not checked for zero first; check it, or call 'fg_GetLowestBitSet', which handles zero [malterlib-no-zero-bit-scan]
  return -1;
}
int g_Use = fg_Template<int>(1);
