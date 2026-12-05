#pragma once
// The precompiled header of plugin-pch-forward-declared.cpp: templates only
// declared, and a class template whose member functions are only declared;
// Inputs/plugin-pch-forward-declared-definitions.h, which the compile includes
// after it, defines them.
#include "malterlib-actor-phase.h"

namespace NForward {
template <typename t_CValue> struct TCGen;

template <typename t_CValue> void fg_Store(t_CValue _Value);
template <typename t_CValue> void fg_Read(t_CValue _Value);

template <typename t_CValue> struct TCHeld {
  void f_Store();
  void f_Read();
};
} // namespace NForward
