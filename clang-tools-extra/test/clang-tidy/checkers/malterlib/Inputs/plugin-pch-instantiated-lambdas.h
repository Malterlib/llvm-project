#pragma once
// The header of plugin-pch-instantiated-lambdas.cpp: templates whose
// instantiations hold lambdas, instantiated by the header itself.
#include "malterlib-actor-phase.h"

DMibStaticStorage extern char const *g_pStatic;

struct CCallable {
  virtual ~CCallable() = default;
  virtual void f_Call() = 0;
};

// A virtual member function is instantiated where its class's vtable is used,
// which a precompiled header leaves to the compile that includes it: that
// compile instantiates f_Call, which names the type of a closure the header
// made.
template <typename t_FFunction> struct TCCallable final : CCallable {
  t_FFunction m_fFunction;
  TCCallable(t_FFunction _fFunction) : m_fFunction(_fFunction) {}
  void f_Call() override {
    t_FFunction fCopy = m_fFunction;
    fCopy();
  }
};

template <typename t_FFunction> CCallable *fg_Wrap(t_FFunction _fFunction) {
  return new TCCallable<t_FFunction>(_fFunction);
}

// Right: the lambda reads the variable of static storage duration.
template <typename t_CValue> void fg_Read(t_CValue _Value) {
  CCallable *pCall = fg_Wrap([&] {
    char const *pRead = g_pStatic;
    (void)pRead;
    (void)_Value;
  });
  pCall->f_Call();
}

// Wrong: the lambda gives it the address of a local.
template <typename t_CValue> void fg_Store(t_CValue _Value) {
  CCallable *pCall = fg_Wrap([&] {
    char Local = 0;
    g_pStatic = &Local;
    (void)_Value;
  });
  pCall->f_Call();
}

// Right: a lambda called in place in a member initializer of a constructor
// of a class template.
template <typename t_CValue> struct TCHolder {
  char const *m_pValue;
  TCHolder(t_CValue) : m_pValue([&] { return g_pStatic; }()) {}
};

// Wrong: a generic lambda, whose call operator the compile that includes the
// header instantiates.
inline auto fg_MakeGeneric() {
  return [](auto _Value) {
    char Local = 0;
    g_pStatic = &Local;
    (void)_Value;
  };
}

// Wrong: a lambda of an inline function, which a precompiled header makes
// with any flags; the compile that includes the header instantiates fg_Wrap
// with its closure type, whose arguments name it.
inline auto fg_MakeStore() {
  return [] {
    char Local = 0;
    g_pStatic = &Local;
  };
}

// Right: a lambda called in place in an inline member function of a class
// template whose instantiation another file makes (an explicit instantiation
// declaration); the compile that includes the header instantiates the member,
// which the header doesn't use.
template <typename t_CValue> struct TCLimits {
  static char const *fs_Get() {
    return [] { return g_pStatic; }();
  }
};
extern template struct TCLimits<int>;

inline void fg_UseInHeader() {
  fg_Read(1);
  fg_Store(1);
  TCHolder<int> Holder(1);
  (void)Holder;
  (void)fg_MakeGeneric();
}
