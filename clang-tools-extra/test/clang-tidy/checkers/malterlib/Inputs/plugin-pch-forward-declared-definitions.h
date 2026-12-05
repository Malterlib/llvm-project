#pragma once
// The definitions of what Inputs/plugin-pch-forward-declared.h declares,
// written in the compile that includes the precompiled header.
DMibStaticStorage extern char const *g_pStatic;

namespace NForward {
template <typename t_CValue> struct TCGen {
  void f_Store();
  void f_Read();
};

// Wrong: the address of a local.
template <typename t_CValue> void TCGen<t_CValue>::f_Store() {
  char Local = 0;
  g_pStatic = &Local;
}

// Right.
template <typename t_CValue> void TCGen<t_CValue>::f_Read() {
  char const *pRead = g_pStatic;
  (void)pRead;
}

// Wrong.
template <typename t_CValue> void fg_Store(t_CValue _Value) {
  char Local = 0;
  g_pStatic = &Local;
  (void)_Value;
}

// Right.
template <typename t_CValue> void fg_Read(t_CValue _Value) {
  char const *pRead = g_pStatic;
  (void)pRead;
  (void)_Value;
}

// Wrong.
template <typename t_CValue> void TCHeld<t_CValue>::f_Store() {
  char Local = 0;
  g_pStatic = &Local;
}

// Right.
template <typename t_CValue> void TCHeld<t_CValue>::f_Read() {
  char const *pRead = g_pStatic;
  (void)pRead;
}
} // namespace NForward
