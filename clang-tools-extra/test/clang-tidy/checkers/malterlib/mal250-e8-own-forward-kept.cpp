// RUN: %check_clang_tidy -std=c++23-or-later %s malterlib-actor-phase %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml', malterlib-actor-phase.KeptConstParameters: true}}" -- -I %S/Inputs

// A function that forwards by a project's own forward, not listed, shows its callers what its target keeps: it may forward.
#include "malterlib-actor-phase.h"
#include "malterlib-concurrency.h"
namespace NFree { template <typename T> struct TCBare { using C = T; }; template <typename T> struct TCBare<T &> { using C = T; }; template <typename T> typename TCBare<T>::C &&fg_Move(T &&_t) noexcept; template <typename T> T &&fg_Forward(typename TCBare<T>::C &_t) noexcept; }
struct CStatic { template <typename T> struct TCBare { using C = T; }; template <typename T> struct TCBare<T &> { using C = T; }; template <typename T> static typename TCBare<T>::C &&fg_Move(T &&_t) noexcept; template <typename T> static T &&fg_Forward(typename TCBare<T>::C &_t) noexcept; };
struct CKeeps { CKeeps(DMibKeepsArgument char const &_c) : mp_p(&_c) {} char const *mp_p; }; struct CCopies { CCopies(char const &_c) : m_c(_c) {} char m_c; };
template <typename T, typename... P> T *fg_New(P &&...p_P) { return new T(NFree::fg_Forward<P>(p_P)...); } // C
template <typename T, typename... P> T *fg_NewStatic(P &&...p_P) { return new T(CStatic::fg_Forward<P>(p_P)...); } // C
void w01() { char L = 0; (void)fg_New<CKeeps>(L); } // W the target keeps it
// CHECK-MESSAGES: :[[@LINE-1]]:47: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void w02() { char L = 0; (void)fg_NewStatic<CKeeps>(L); } // W
// CHECK-MESSAGES: :[[@LINE-1]]:53: warning: 'L' ends with its scope, but what is kept here refers to it (given to a parameter dec{{.*}}
void c01() { char L = 0; (void)fg_New<CCopies>(L); } // C the target copies
void c02() { char L = 0; (void)fg_NewStatic<CCopies>(L); } // C
