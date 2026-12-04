# Writes Functions const member functions, each a chain of Count `||` terms
# (a member call on a member pointer given a local reference and a string
# literal), then After statements that each call a function. The solver
# carries a state along each chain of blocks one edge reaches and drops the
# registers that aren't live at each such edge: many registers, many of them
# dropped at each edge. The translation unit has what makes one rule's engine
# run on the functions (Rule): set, a const member (members that never change);
# static, a DMibStaticStorage variable; entries, a DMibActorEntriesOf member;
# part, the functions declared DMibReturnsPart(); tl, the functions declared
# DMibReturnsThreadLocal. The last function, f_Wrong, breaks the rule: its
# report is printed only when the run finishes (a run the CPU limit stops
# exits with 0 on macOS).
import sys

Rule = sys.argv[1]
Functions = int(sys.argv[2])
Count = int(sys.argv[3])
After = int(sys.argv[4])
Lines = ['#include "malterlib-actor-phase.h"',
         'struct CToken { int m_Kind = 0; };',
         'struct CTokens',
         '{',
         '\tbool f_IsText(CToken const &_Token, char const *_pText) const;',
         '\tCToken const &f_Get(int _i) const;',
         '};',
         'int fg_Value(int _i);']
Result, Parameters, Returned = 'int', 'int _i', 'Sum'
Annotation = ''
# The rule's wrong function: its declaration in CHolder and its definition.
Wrong = ('void f_Wrong();', ['void CHolder::f_Wrong()', '{', '\tconst_cast<int &>(m_Const) = 1;', '}'])
if Rule == 'static':
    Lines += ['struct CDescription { int m_Value; };',
              'inline CDescription const gc_Description{};',
              'DMibStaticStorage inline CDescription const *g_pStatic = &gc_Description;']
    Wrong = ('void f_Wrong(CDescription const *_p) const;',
             ['void CHolder::f_Wrong(CDescription const *_p) const', '{', '\tg_pStatic = _p;', '}'])
elif Rule == 'entries':
    Lines += ['struct CEntry { int m_Value = 0; };',
              'template <typename T> struct TCPool { T *f_GetFirst(); };',
              'struct CEntries',
              '{',
              '\tDMibActorEntries(Destroy) TCPool<CEntry> mp_Pool;',
              '\tDMibActorEntriesOf(mp_Pool) CEntry *m_pEntry = nullptr;',
              '\tCEntries() = default;',
              '\tCEntries(CEntries const &) = delete;',
              '\tCEntries &operator = (CEntries const &) = delete;',
              '\tvoid f_Wrong(CEntry *_p);',
              '};']
    Wrong = (None, ['void CEntries::f_Wrong(CEntry *_p)', '{', '\tm_pEntry = _p;', '}'])
elif Rule == 'tl':
    Lines += ['struct CPlain { int m_Value; };', 'inline thread_local CPlain t_X;', 'inline CPlain g_Shared;']
    Wrong = ('DMibReturnsThreadLocal CPlain *f_Wrong() const;',
             ['CPlain *CHolder::f_Wrong() const', '{', '\treturn &g_Shared;', '}'])
    Result, Parameters, Returned = 'CPlain *', 'int _i, int &_Sum', '&t_X'
    Annotation = 'DMibReturnsThreadLocal '
elif Rule == 'part':
    Result, Parameters, Returned = 'int const *', 'int _i, int &_Sum', '&m_Value'
    Annotation = 'DMibReturnsPart() '
    Wrong = ('DMibReturnsPart() int const *f_Wrong(int const *_p) const;',
             ['int const *CHolder::f_Wrong(int const *_p) const', '{', '\treturn _p;', '}'])
elif Rule != 'set':
    sys.exit('unknown rule ' + Rule)
Lines += ['struct CHolder', '{', '\tCTokens const *mp_pTokens = nullptr;',
          '\tint const m_Const = 0;' if Rule == 'set' else '\tint m_Value = 0;']
for Function in range(Functions):
    Lines.append('\t%s%s f_Chain%d(%s) const;' % (Annotation, Result, Function, Parameters))
if Wrong[0]:
    Lines.append('\t' + Wrong[0])
Lines.append('};')
for Function in range(Functions):
    Lines += ['%s CHolder::f_Chain%d(%s) const' % (Result, Function, Parameters),
              '{',
              '\tauto const &Previous = mp_pTokens->f_Get(_i);',
              '\tbool bAny',
              '\t\t= ' + '\n\t\t|| '.join('mp_pTokens->f_IsText(Previous, "t%d")' % Term for Term in range(Count)),
              '\t;',
              '\tint Sum = bAny;']
    Lines += ['\tSum += fg_Value(%d);' % Statement for Statement in range(After)]
    if Result != 'int':
        Lines.append('\t_Sum = Sum;')
    Lines += ['\treturn %s;' % Returned, '}']
Lines += Wrong[1]
print('\n'.join(Lines))
