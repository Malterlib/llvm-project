# Writes awaits nested Count deep in each other's arguments,
# `co_return co_await fg_F(co_await fg_F(...))`, in the places the checks
# walk: an actor's coroutine with an annotated collection, the cleanup closure
# of an async destroy, a coroutine lambda capturing locals by reference, and
# a template coroutine instantiated (a warning in an instantiation), with a
# cast in the innermost argument.
import sys

Count = int(sys.argv[1])
Nested = 'fg_F(m_Entries[1] + const_cast<int &>(Local))'
for _ in range(Count):
    Nested = 'fg_F(co_await %s)' % Nested
Plain = '0'
for _ in range(Count):
    Plain = 'co_await fg_F(%s)' % Plain
Lines = [
    '#include "malterlib-actor-phase.h"',
    '#include "malterlib-async-destroy.h"',
    'NMib::NConcurrency::TCFuture<int> fg_F(int _Value);',
    'struct CDeepActor : NMib::NConcurrency::CActor',
    '{',
    '\tDMibActorEntries(Insert) NMib::NContainer::TCMap<int, int> m_Entries;',
    '\tNMib::NConcurrency::TCFuture<int> f_Nest(int const &_Value)',
    '\t{',
    '\t\tint const Local = _Value;',
    '\t\tauto Restore = co_await NReal::fg_AsyncDestroy([&]() -> NMib::NConcurrency::TCFuture<int> { co_return co_await %s; });' % Nested,
    '\t\tauto fInner = [&]() -> NMib::NConcurrency::TCFuture<int> { co_return co_await %s; };' % Nested,
    '\t\tco_await fInner();',
    '\t\tco_return co_await %s;' % Nested,
    '\t}',
    '\ttemplate <typename tf_CType>',
    '\tNMib::NConcurrency::TCFuture<int> f_Template(tf_CType bad_name)',
    '\t{',
    '\t\tint const Local = bad_name;',
    '\t\tco_return co_await %s;' % Nested,
    '\t}',
    '};',
    'NMib::NConcurrency::TCFuture<int> fg_Use(CDeepActor &_Actor) { co_return co_await _Actor.f_Template(1); }',
    'NMib::NConcurrency::TCFuture<int> fg_Plain() { co_return %s; }' % Plain,
]
print('\n'.join(Lines))
