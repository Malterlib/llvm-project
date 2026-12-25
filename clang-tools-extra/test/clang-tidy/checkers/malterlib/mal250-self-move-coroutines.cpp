// RUN: %check_clang_tidy -std=c++20-or-later %s malterlib-self-move %t -- -config="{CheckOptions: {malterlib.OptionsFile: '%S/Inputs/ClangTidyOptions.yaml'}}" -- -I %S/Inputs

// malterlib-self-move in coroutines: what is awaited and returned is gone through once, in order. W is a defect, C is
// right.

namespace std { template <typename R, typename...> struct coroutine_traits { using promise_type = typename R::promise_type; }; template <typename P = void> struct coroutine_handle { static coroutine_handle from_address(void *) noexcept; coroutine_handle() noexcept; template <typename Q> coroutine_handle(coroutine_handle<Q>) noexcept; }; struct suspend_always { bool await_ready() noexcept; void await_suspend(coroutine_handle<>) noexcept; void await_resume() noexcept; }; }
namespace NMib { template <typename T> T &&fg_Move(T &_v) noexcept { return static_cast<T &&>(_v); }
namespace NStorage {
template <typename T> struct TCUniquePointer { TCUniquePointer(); explicit TCUniquePointer(T *_p); TCUniquePointer(TCUniquePointer &&); TCUniquePointer &operator = (TCUniquePointer &&); ~TCUniquePointer(); T *operator -> () const; T &operator * () const; T *f_Get() const; explicit operator bool () const; T *m_p; };
template <typename T> struct TCSharedPointer { TCSharedPointer(); TCSharedPointer(TCSharedPointer const &); TCSharedPointer(TCSharedPointer &&); TCSharedPointer &operator = (TCSharedPointer const &); TCSharedPointer &operator = (TCSharedPointer &&); ~TCSharedPointer(); T *operator -> () const; T &operator * () const; T *f_Get() const; explicit operator bool () const; T *m_p; };
} }
using namespace NMib; using namespace NMib::NStorage;
struct CS { CS(); CS(CS const &); CS(CS &&); CS &operator = (CS const &); CS &operator = (CS &&); ~CS(); int *m_p; };
struct CN { TCUniquePointer<CN> m_pNext; TCSharedPointer<CN> m_pShared; }; using CUp = TCUniquePointer<CN>; using CSp = TCSharedPointer<CN>; extern CSp g_sp;
struct CFut { struct promise_type { CFut get_return_object(); std::suspend_always initial_suspend(); std::suspend_always final_suspend() noexcept; void return_value(int); void unhandled_exception(); }; bool await_ready(); void await_suspend(std::coroutine_handle<>); int await_resume(); }; CFut fg_F(int); CFut fg_FU(CUp &); CFut fg_FS(CS &);
CFut k01(CUp _p) { auto &Next = _p->m_pNext; co_await fg_FU(_p = fg_Move(Next)); co_return 1; } // W in what is awaited
// CHECK-MESSAGES: :[[@LINE-1]]:66: warning: the source of this move is in what '_p' owns
CFut k02(CUp _p) { auto &Next = _p->m_pNext; co_return ((_p = fg_Move(Next)), 1); } // W in what is returned
// CHECK-MESSAGES: :[[@LINE-1]]:63: warning: the source of this move is in what '_p' owns
CFut k03(CSp _p) { co_await fg_F((_p = fg_Move(_p->m_pShared), g_sp = _p, 1)); co_return 1; } // W kept after
// CHECK-MESSAGES: :[[@LINE-1]]:40: warning: the source of this move is in what '_p' owns
CFut k04(CSp _p) { co_await fg_F((g_sp = _p, _p = fg_Move(_p->m_pShared), 1)); co_return 1; } // C kept before
CFut k05(CS _a) { co_await fg_FS(_a = fg_Move(_a)); co_return 1; } // W
// CHECK-MESSAGES: :[[@LINE-1]]:39: warning: '_a' is moved into itself
