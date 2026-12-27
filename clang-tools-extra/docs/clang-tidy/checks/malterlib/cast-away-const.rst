.. title:: clang-tidy - malterlib-cast-away-const

malterlib-cast-away-const
=========================

Finds where const is taken away from what no declaration allows it to be
taken from. Const may be taken away only from what a declaration annotated
``DMibCastsAwayConst`` points or refers to, or from what the function itself
holds without const; the annotation travels to the callers, who are judged at
the call for what they give. Decided one function body at a time against
declarations, never a callee's body.

.. code-block:: c++

  void fg_Overwrite(CEntry *const &_r)
  {
    const_cast<CEntry *&>(_r) = &g_Foreign; // warning: its callers may give it as const
  }

  void fg_Reset(DMibCastsAwayConst CEntry *const &_r)
  {
    const_cast<CEntry *&>(_r) = nullptr; // fine: declared so
  }

  void fg_Use(CEntry const &_Entry)
  {
    CEntry *p = nullptr;
    fg_Reset(p); // fine: its own non-const local
    fg_Reset(_Entry.m_pNext); // warning: what it has as const
  }

Where const is taken away (the sites): a ``const_cast``, a C-style or
functional cast that drops const at any pointer level (the levels
``-Wcast-qual`` compares), in C an implicit conversion between pointers that
drops const (judged like the cast it stands for), a call of a cast helper (a function whose
parameter declared ``DMibReturnsPart()``, without the const of what it
designates, is its result type, like ``fg_RemoveQualifiers``: ``T &`` from
``T const &``, ``T *`` from ``T const *``), a pointer to non-const made from an integer, a bit
cast or a typed ``memcpy`` of a pointer to const into a pointer to non-const
(compared position by position through records and arrays; an array operand of
``memcpy`` is the pointer its decay gives; a member declared
``DMibCastsAwayConst`` that other bytes fill is a store that isn't judged, and
reported), a pointer to const given to the C variable arguments of any callee
whose type is variadic (a function, a member, a constructor, a call operator, a
lambda, through a pointer or a member pointer) without a format attribute, or
of a C function without a prototype (from its first argument; never the
builtins of the variable arguments themselves, ``va_start``, ``va_end`` and
``va_copy`` in every spelling, whose operands are the list and the last named
parameter), a union of a pointer to
const with another member, an argument given to a parameter declared
``DMibCastsAwayConst`` and the object of a const member function declared so,
for every kind of call (also the coroutine promise's ``return_value``,
``yield_value``, ``await_transform`` and constructor, an explicit object
parameter, a placement ``new``), each argument bound to its parameter from the
call and the callee's type. The calls of an actor's member
function (``Actor(&C::f, ...)``, ``Actor.f_Bind<&C::f>(...)``,
``f_BindByValue``) are calls: their arguments are judged as given to it; any
other pointer to a function with a parameter, or a const member function,
declared so is reported where it is formed, also as a template argument, judged
from the converted argument whatever the source wrote (a cast, an overload, an
explicit specialization, a default). Nothing in an unevaluated operand
(``sizeof``, ``alignof``, ``decltype``, ``noexcept``, a ``requires``
expression, ``typeid`` of what isn't polymorphic, the controlling expression
and the associations ``_Generic`` doesn't select, the arm and the condition
``__builtin_choose_expr`` doesn't choose, the arguments of a builtin that
doesn't evaluate them, such as ``__builtin_constant_p`` and
``__builtin_assume``, the expressions of a statement's attributes, such as
``[[assume(...)]]``) is a site, but each is listed; the arguments of a class
template named there are formed all the same. ``DMibCastsAwayConst`` on a
parameter of an Objective-C method or of a block is a misuse and credits
nothing: a message or a block's call isn't judged at what it gives.

A parameter declared ``DMibCastsAwayConst`` whose type has no const to take
away is a misuse only when the type as WRITTEN can never have const at that
level; in an instantiation of a template whose written type can (``CUserData *``
of a class used with a const and a non-const element type, ``T *..._p``), a
type without const is nothing to remove, as for a forwarding reference.

Every node of the translation unit is classified once, by its class of
clang's list, its cast kind and its operator, as a wrapper, a conversion, an
initialization, a call, an unevaluated operand, a leaf, an operation, a
statement or a closure; every walk of the check asks that one table. What it
doesn't model (an ``asm`` statement, OpenMP, OpenACC and a few other
extensions) is listed, and reported where it is given what holds a pointer to
const, also an integer made from one. Every type is classified the same way,
by its class: a level (a pointer, a reference, a member pointer, a block
pointer, an Objective-C object pointer), a wrapper looked through (a typedef,
an atomic, an attributed, parenthesized, decayed or substituted type, a
deduced or ``decltype`` type, ...), a record or an array (compared position by
position), a function, a leaf; one the check doesn't model (an OpenCL pipe,
HLSL) is reported where it is at a level of a conversion.

The operand of a site is followed to its root through a closed list of
spellings that keep the object (parentheses, conversions that keep it, ``&*``,
moves, ``std::as_const``, pointer arithmetic, a by-value member, both arms of
a conditional, a reference local, a pointer local written only by its
initializer, a ``DMibReturnsPart`` call, a recognised owner accessor); never
across a closure. The root is justified when it is a place the function holds
without const (level 1 only), a declaration declared ``DMibCastsAwayConst``
whose type covers the level, or ``this`` of a const member function declared
so. An object declared const, a string literal or a temporary made const is
reported whatever is annotated. A local reference declared ``DMibCastsAwayConst`` is the
explicit opt-out: this cast is meant, and its reason is outside of the body. It is
read as the names rule of :doc:`malterlib-actor-phase <actor-phase>` reads it, so one
word answers both: what the reference is bound to isn't judged, and a site that names
the reference itself, or gives its address, is clean. It says so of itself only: what
is reached through it (a part of it, what a pointer in it or a function called on it
gives), or another reference or pointer that is bound to it, is judged by what the
reference is bound to. Not one to a pointer, a static one, or one that can name a
collection declared ``DMibActorEntries``, where both checks report. A site whose result is only loaded, compared,
made const again, discarded, offset and then one of these, or converted to an
integer in the same expression takes nothing away.

A cast or a bit cast (or, in C, an implicit conversion) that adds const below
a level without it (``T **`` to ``T const **``, what ``-Wcast-qual`` flags for adding
const), through which a pointer to const can be stored where a pointer to
non-const is read back, is reported unless its result is consumed, whatever
its operand is.

Every store into a pointer or integer declared ``DMibCastsAwayConst`` is
judged where it is written, as a site whose operand is the stored value. So
that every store is one written so, a view of such a declaration without const
(a reference to non-const bound to it, a structured binding that isn't const,
its address, a pointer to it as a data member, ``&C::m``, also as a template
argument, a cast or a cast helper that takes the const of a view of it away)
is reported where it is made, unless its result is consumed; a direct store, a
step of itself and a lambda's capture by reference (in which its stores are
direct) are not views, nor is a template's use of its parameter, which is
judged where the template argument is written. An integer that holds a pointer
is declared so itself: the annotation on a reference to an integer that isn't
const is a misuse.

A pointer made from an integer is judged by the pointer the integer is made
from, followed on through the integer (and through any cast on the way) to its
root, also through a bit cast of the integer and a statement expression's
value, and judged at the levels the root's own type has const: integer
arithmetic in which exactly one operand is made from a pointer is that pointer
(a tag, an alignment, an offset), whatever the other operand is; the result of
a function declared to give back what exactly one of its integer parameters is
(``DMibForwardsArgument`` or ``DMibReturnsPart()`` on it: an alignment helper)
is that argument, as the arithmetic written out is; an integer
declared ``DMibCastsAwayConst`` is such a pointer operand too; an operand whose
outermost operation is a mask with an integer constant below 4096 (``x & 1``) is
a tag, not a pointer operand, so ``(T *)((umint(old) & 1) | umint(new))`` is
judged by ``new``; a mask whose bits a shift or a multiplication moves isn't a
tag but a pointer operand. A tag made from what may hold a pointer is allowed only
beside exactly one whole pointer operand: pieces of a pointer put together
again aren't a constant. Made from more than one pointer operand, or from none,
it is reported unless it is a constant. The walk goes on through a conversion
to a narrower integer: a pointer truncated and widened back is judged by that
pointer. An integer that is, through widening conversions alone, one
expression narrower than a pointer (a file descriptor, a 32-bit id) can't
carry a pointer, and is accepted only when the function itself never converts
a pointer, or an integer made from one, to an integer narrower than a pointer
(no store is tracked: an integer of a pointer's size whose making isn't seen
counts as made from one when the function makes an integer from a pointer
anywhere); in a function that does, every such narrow integer is one of
unknown origin, reported. Arithmetic that combines narrower parts is not
accepted.

What is given to a parameter or object declared ``DMibCastsAwayConst``, and
what is stored into a declaration declared so, is judged at the levels the
function holds const itself: where its own type has no const, nothing is taken
away. A store is any initialization, assignment (also compound, of an integer,
which stores the declaration's value combined with what is given), aggregate
initialization in braces or parentheses, member initializer, or ``return`` of
an integer result declared so, also through a conditional's arms or a comma's
right side. What the peeling can't follow to the end (a depth cut-off) is
reported. A site written in a macro's body is reported where the macro is
expanded, with a note where it is written.

A pointer into a non-default address space (``__attribute__((address_space(
N)))``, a thread's segment) made from an integer is no site: it designates no
object of the program's own space. An integer loaded through such a pointer
is taken as an integer declared ``DMibCastsAwayConst`` (what the platform
keeps there is the thread's own address); an integer local holding one
doesn't peel, as any integer local. An external function whose integer
result holds an address is listed in :option:`AddressResultFunctions`.

No site in the body of a function declared ``DMibUnverified`` is reported:
the framework's primitives (a cast past a header, a tagged or integer link,
container_of, placement storage) whose declarations are taken as given (see
:doc:`malterlib-actor-phase <actor-phase>`). Its callers are judged as
anywhere else, and its constructor initializers are not its body.

``DMibUncheckedAddress`` (``[[clang::annotate("malterlib-unchecked-address")]]``)
on an integer or pointer parameter is the explicit opt-out of the platform
layer's conversions between integers and addresses whose origin the check
doesn't follow, ``fg_UncheckedAddress<T *>(umint _Value)`` and
``fg_UncheckedInteger(T const volatile *_pValue)`` (beside ``fg_Unannotated``
and ``DMibUnverified``). Callers give such a parameter any integer, or any
pointer, also to const. In the declaring function's own body the cast of that
parameter to a pointer is no site; an integer computed from it, or the
parameter reached through a capture, is judged as anywhere. What such a
function gives back keeps nothing of the opt-out: a pointer result is a
mutable pointer of unknown origin, as an external function's, and an integer
result is an integer that isn't declared, so a pointer to non-const made from
it, or giving it to an integer declared ``DMibCastsAwayConst``, is reported.
On anything but an integer or pointer parameter (a reference, a class, a
``bool``, a function, a member) the annotation is a misuse, reported at the
declaration, and credits nothing.

Enabling the check
------------------

The check does nothing unless its option `Enabled` is `true`: naming it among
the checks, also through ``malterlib-*``, isn't enough, so that it isn't run on
code that has none of its annotations yet. Turn it on in the Malterlib options
file (the file ``malterlib.OptionsFile`` names):

.. code-block:: yaml

  malterlib-cast-away-const.Enabled: true

or in the ``CheckOptions`` of a ``.clang-tidy`` file, or on the command line:

.. code-block:: console

  clang-tidy --checks='-*,malterlib-cast-away-const' \
    --config="{CheckOptions: {malterlib.OptionsFile: 'Malterlib/Core/ClangTidyOptions.yaml', malterlib-cast-away-const.Enabled: true}}" ...

A ``.clang-tidy`` value wins over the options file's.

With the annotation checks
--------------------------

The new engine of malterlib-actor-phase and malterlib-thread-local-storage
asks this check's facts of declarations whether or not it is enabled: at a
cast that takes const away, the view the cast forms is of the declarations
this check's peeling traces its operand back to (a pointer local written only
by its initializer, a reference local, a conditional's arms, a comma, casts
that keep the object), judged as any view those checks judge: consumed where
it is formed, or reported there. A cast whose operand traces to no declaration
(a call's result, a value held in a struct member, a capture) is reported by
this check when it runs (its option `Enabled` is `true` and it is named among
the checks of the run); when it doesn't, those checks report it for each
annotated slot or collection of the type the cast gives, as before. A cast
this check allows as a place it can't name (a non-const reference a call
gives) is reported by them either way.

Options
-------

.. option:: Enabled

   Whether the check runs. Default is `false`: off, it matches nothing and
   costs nothing.

.. option:: CastsAwayConstFunctions

   Functions whose parameters are taken as declared ``DMibCastsAwayConst``,
   ``Name`` or ``Name:Index``: by default the C library's functions that give
   back a pointer to non-const into what they are given as const (``strchr``,
   ``strstr``, ``memchr``, ``bsearch``, the ``strto*`` family and their wide
   forms) and ``__builtin_assume_aligned``'s first. An overload that gives
   back a pointer to const isn't one.

.. option:: ReadOnlyDeclarations

   Parameters (``Name:Index``) and fields (``Class::Name``) declared without
   const that only read: giving them the result of a site consumes it. A
   field that holds a function's pointer, ``Class::m_fLookup`` or
   ``Class::m_fLookup:Index``, names the C variable arguments of the calls
   through it that only read (at that index, or every one); such a report
   names the field. The
   class may be named through a typedef or an alias (``z_stream::next_in`` for
   ``z_stream_s``'s field). By default ``execve``'s and ``execv``'s argument vectors and
   ``iovec::iov_base``; third-party ones belong in the options file.

.. option:: MemoryCopyFunctions

   The functions that copy bytes, typed at their arguments: ``memcpy``,
   ``memmove``, ``mempcpy``, ``memccpy``, ``fg_MemCopy`` and ``fg_MemMove``.

In every list, a builtin is also named by the library function it stands for:
``__builtin_<name>`` is ``<name>`` (the name clang calls when it emits the
builtin as a library call), and its fortified form ``__builtin___<name>_chk``
and inline form ``__builtin_<name>_inline`` are ``<name>`` too, so
``__builtin_strchr``, ``__builtin_memchr``, ``__builtin___memcpy_chk`` and
``__builtin_memcpy_inline`` are on the lists with their library functions.

.. option:: AddressResultFunctions

   The external functions whose integer result holds an address (the
   result counterpart of CastsAwayConstFunctions): their result is credited
   as an integer declared ``DMibCastsAwayConst``, so a pointer to non-const
   made from it, or a result declared so given it, is no report. None by
   default; the platform's (``pthread_self``, ``_Unwind_GetIP``) belong in
   the options file.

.. option:: BitCastFunctions

   The functions that give their argument's bits as another type:
   ``std::bit_cast``.

.. option:: DebugSites

   ``list`` prints every site the check sees with its outcome (reported,
   justified by which root, consumed how, not a site with its reason, not
   judged with its reason), one line each, for the accounting gate.

Limits
------

Bodies in system headers aren't analysed. Byte-level punning isn't followed: a
``memcpy`` into ``void *`` or raw bytes, a byte buffer reinterpreted as a type
that holds pointers, a ``reinterpret_cast`` through a ``char *`` kept in a
local, an integer's own storage reinterpreted as a pointer object
(``*(T **)&Bits``, an atomic integer that holds a pointer). Const at level two
or deeper lost or added through a pointer type with fewer levels
(``*(int *const *)pVoid`` in a comparison callback over an array of
``int const *``, ``*(T const **)(void *)pp``) has no site: neither the
compiler nor this check sees it. Arithmetic that leaves the object isn't
followed: an offset, a difference of two pointers added back, a few bits of
one pointer mixed into another whole pointer (``(T *)((umint(p) >> 12 << 12) |
(umint(pC) & 0xFFF))`` is judged by ``p``). A pointer truncated to a narrower
integer in one function and widened back in another (through a parameter, a
member, a call's result, a callee given the integer) is accepted; it can be the
pointer only where addresses fit the narrower type. A function named as a
recognised move or forward in a namespace nested in ``NMib`` is trusted to be
one. Annotations are compared within a translation unit only: a declaration
annotated in one and declared without the annotation in another isn't
seen. The implicit call of a ``cleanup`` attribute's function, which isn't in
the AST, isn't judged at what it gives. A pointer or reference cast between
unrelated record types whose members differ in const (``((CB *)&A)->m_p``
with ``CA { int const *m_p; }`` and ``CB { int *m_p; }``) isn't followed into
the members: positions are compared for bit casts, typed copies and unions
only. A function pointer cast that adds const to a parameter's pointee
(``(void (*)(int const *))&fg_TakesNonConst``) lets callers give const objects
to a function that writes through them: neither the compiler nor this check
has a site there; the same holds for a member function pointer cast that adds
const to the object (``void (S::*)()`` to ``void (S::*)() const``). The
operand of ``__builtin_dynamic_object_size`` is judged as evaluated, although
clang doesn't evaluate it when it has side effects: such a site is reported on
code that never runs.
