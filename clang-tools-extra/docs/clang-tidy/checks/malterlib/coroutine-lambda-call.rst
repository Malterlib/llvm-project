.. title:: clang-tidy - malterlib-coroutine-lambda-call

malterlib-coroutine-lambda-call
===============================

Finds ``TCFuture`` lambda coroutines that use their captures after a
suspension and are called directly, or whose closures are given to something
that can call them directly. The coroutine refers to its captures through the
closure object, which is often a temporary that is gone after the first
suspension.

.. example-before
   TCFuture<void> fg_Timeout(double _Seconds);
   TCFuture<int> fg_Example(int Value)
   {

.. example-after
     co_return 0;
   }

.. code-block:: c++

  co_await [=]() -> TCFuture<int>  // warning
    {
      co_await fg_Timeout(1.0);
      co_return Value;
    }
    ()
  ;

  co_await fg_CallSafe  // fine
    (
      [=]() -> TCFuture<int>
      {
        co_await fg_Timeout(1.0);
        co_return Value;
      }
    )
  ;

A closure in a local of static storage duration that captures only copies,
``static const auto s_fRetry = [nLimit = fg_GetRetryLimit()](int _nAttempt) ->
TCFuture<bool> { ... };``, is never destroyed, so calling it directly isn't
reported; a copy of it in an automatic local is followed like any other
closure, and one that captures by reference is reported as before. A name of
a constant that isn't an odr-use, ``c_Size`` of ``constexpr int c_Size =
4096;`` read as a value, is no use of a capture.

Run such lambdas through ``fg_CallSafe``, ``g_Dispatch``, ``self /`` or an
actor functor, which keep the closure alive while it runs; what its result
refers to of its captures, like ``co_return &Value`` into a ``TCFuture<int
const *>``, also of a member of it, through any number of local references
to it, either of a conditional, ``&(bChoose ? Value : g_Value)``, a cast,
a prefix increment, ``++Value``, or a function that
returns what it is given, ``&fg_Const(Value)``, or a constructor of the
result that keeps its address, also by ``std::addressof``, through a
conditional, ``bKeep ? &_Value : nullptr`` (only the value a constant
condition chooses), or a local pointer or reference of the
constructor, ``int const *pSaved = &_Value;``, the one the
conversion selects (but not in a discarded branch of an ``if constexpr``, nor
in one that a constant condition never takes; and of a local view the result
is made from, not what an assignment of all of it, ``Result =
CStrSpan{nullptr, 0}``, replaces, nor what a return that never runs gives,
like after another ``co_return``), also ``std::addressof(Value)`` (but not the address of a static
member, ``&Data.ms_Value``), an array of a capture, or a pointer that a member function of a
capture gives, or the address of what one returns a reference to,
``&Value.f_Get()``, also an overloaded operator, ``&Values[0]`` (not one whose
body can be seen to return what isn't in the object, like ``return "Name";``,
also through a local that is not changed, ``int const *pValue = &g_Value;
return pValue;``, or what a pointer of a view holds, ``return mp_pStr;`` of
``CStrSpan::f_GetStr()``, which is what the view refers to, also plus a
number, ``return m_pStr + m_Length;``, also forwarded from the getter of a
base, ``return CImp::f_GetStr();`` of ``CStrPtr``, or only the branch a
constant condition selects, ``t_bDefault ? "Default" : m_Name``, but not a
static local it assigns what is in it, ``s_pValue = &m_Value``), a reference member of an aggregate bound to a capture or a
part of it, ``CRef{Value.m_Value}``, also made with parentheses, ``CRef(Value)``, the address of the copy of the closure
that an explicit object parameter taken by value is, ``&_Self``, what a
shared or unique owner it captures owns, unless the result holds by value a
keeper of it, or, of a use that keeps it before a suspension, the frame of
the call holds one in scope at the use, ``auto pKeep = pJob; auto *pValue =
&pJob->m_Value;`` (the copies themselves are the closure's, which no keeper
keeps), by type as reference capture tells
(:doc:`coroutine-reference-capture`), an owner of what is borrowed, made in
place, ``co_return CReadResult{pPage, CStrSpan(pPage->m_Text, 64)}``, also of
a lambda called directly that doesn't suspend, whose closure the result
outlives, ``co_return CReadResult{pJob, &pJob->m_Value}``, or of the
result's type, ``co_return fg_Move(Result)`` or ``co_return Result`` of a
local ``CReadResult``, which moves it, however
it was given the owner (a keeper that owns another object of a fitting type
isn't reported where the provenance can't tell the two owners apart, a
parameter or what a body that can't be seen gives; two locals made each of
its own, ``[pJob, pOther]() -> TCFuture<CReadResult> { co_return
CReadResult{pOther, &pJob->m_Value}; }``, are reported; an owner a capture
holds replaced in the closure's body
before the result is made, ``pPage = fg_ReadPage(); co_return
CReadResult{pPage, Text};``, is), and a
copy of a ``sharedbuffer`` owner, a ``CStr``, which is a value of its own,
``Result.m_Branch = Branch``,
and of a parameter captured by copy, a result made by a constructor that keeps the address of a
capture it is given, in its initializers or its body (not where a constant
condition never runs, ``if (false)`` or ``false ? _pValue : nullptr``), also cast to another
pointer, ``m_pValue(static_cast<void const *>(&_Value))``, or binds a reference
member to what a pointer it is given points to, ``m_Value(*_pValue)``, or takes
the address of a member of it, ``m_pValue(&_pValue->m_Value)``, or through the
constructor it delegates to, ``CResult(int const &_Value) : CResult(&_Value)``,
or of a base, ``CResult(int const &_Value) : CBase(_Value)``, also braced,
``m_pValue{&_Value}``, and a reference member bound to either of a
conditional, ``m_Value(bChoose ? _Value : g_Value)``, also through a cast to a
reference, ``&static_cast<int const &>(_Value)``, or more constructors of bases
than can be looked into, or one whose body can't be seen, defined in another
file, other than a copy or a move, which can keep it, also through a
helper that gives back what it is given, ``&fg_Const(_Value)``, or a member
function it calls that keeps it in the object, ``f_Set(_pStr)``, what a
function whose body can't be seen makes of a capture it is given, ``co_return
fg_SpanOf(Text)`` (not of a copy of a number, ``fg_Name(Value)``),
but not in a local of the constructor, (also the conversion ``co_return`` makes into a
result of another type, which is judged by type, since the promise selects it and is never
looked into: a result that can hold a pointer, a reference or a view can keep a capture
given as an lvalue, ``co_return Value;``, whichever constructor would be selected, not one
given as an rvalue, ``co_return fg_Move(Value);``),
or the object a ``[*this]``
capture copies, also through a local or a view made of it (but not a number
computed from it, or a value copied from what such a pointer points to, like
``co_return *pValue``), is gone after that,
and is reported for these too, in a template in its instantiations, where a
getter of a capture of a dependent type is known, also a virtual one called
on a capture that is a value, whose type is what it is, ``Value.f_Get()``. A local record that isn't a
view returned by name carries what is put in each of its members: an address
assigned into it, ``CResult Result{}; Result.m_pValue = &Value; co_return
Result;``, also one it is made with, is reported as ``co_return
CResult{&Value};`` is. A lambda held in a variable is
reported too (also through any number of local copies of it, each followed to
what it is given to), and so is a closure that is given to anything else, like a
``TCFunction``, a function that is not in `SafeCallees`, or the caller, since
that can call it directly. A closure moved into a shared pointer with
``fg_ToSharedPointer`` is fine when that pointer is only given to
``fg_CallSafe``, directly or through a local. A function wrapper that holds
the closure, like ``TCFunctionMovable<…>(Lambda)`` or a parameter of that
type, is followed like the closure itself, and so is a local one at each
use the definition that gives it the closure reaches: its initializer, an
assignment, ``fRead = [...]``, also through a local reference bound to it,
and a local moved or copied from it at a use of it the closure reaches. Each
assignment and ``f_Clear()`` of it ends what it held: a use that only other
values reach, a call before the closure is assigned or after it is replaced,
cleared or assigned ``nullptr``, isn't the closure's, and a closure replaced
or cleared before any use is destroyed without running, which is nothing.
Calling it, like ``fFunction()``, is a direct call, and a const member
function of it whose result can't hold it, a presence check like ``if
(fRead)`` or ``fRead.f_IsEmpty()``, is nothing. Where a closure that refers
to the wrapper gives it a value or clears it, which closure a use sees can't
be told: one that holds only the closure over its scope is followed, and
nothing is said of another, a known miss. A lambda that captures the closure or its local, by reference or
by copy, and is only called in the scope, ``[&] { ... }()`` or
``fg_CallSafe([&fRead] { return fRead(); })``, runs there: its capture is
nothing, and the uses in its body are followed. ``f_Bind``
and
``f_BindByValue`` keep it alive only when they bind
``CActor::f_DispatchWithReturn`` and get it first; another bound function,
or an argument of the dispatched function, gets it to keep or drop; so does a
function given to ``f_Invoke`` or ``f_DispatchWithReturn`` that is not their
first argument. The
result of a statement expression leaves the scope it is made in.

A direct call runs the coroutine until it first suspends, while the closure is
there, so a lambda that uses its captures only before its first suspension may
be called directly and go anywhere. What the first ``co_await`` awaits runs
before it suspends. A use in a lambda the coroutine makes counts as after a
suspension, since that lambda can be called at any time, unless the lambda
captures a copy. Before the first suspension, the copies the lambda captures,
and a copy of the object, ``[*this]``, may only be used as values: read as
scalars, copied or moved into values that are not views, or given to functions
that return a ``TCFuture``, whose coroutines are held to the same rules. Any other use counts as a use after the suspension where what it makes keeps it
past it, told by the same rules as what a use does to the storage (below): kept
beyond the frame, in a member, a global, the result or a closure that runs
later, or held in a name of the frame, a local reference or pointer, a binding
or a capture of a closure that isn't called where it is made, that reads,
writes, gives or keeps it, wherever that name is. The address of a reference
follows the rules of a pointer: kept in a local that is only compared, ``CJob
*pLocal = &_Job; co_return pLocal == nullptr;``, or converted to an integer,
``reinterpret_cast<umint>(&_Job) != 0``, it touches nothing; an integer made of
it is its value, compared, tested, logged or returned as a number it touches
nothing, and converted back to a pointer it is the pointer again, ``auto
Address = reinterpret_cast<umint>(&_Value); co_await ...; co_return
*reinterpret_cast<int *>(Address);`` reads it. What is put in a
record held by value in the frame that isn't a view, an owner nor an actor is
carried by the member it is put in, by an aggregate, an assignment to the
member or a copy or move assignment the compiler defines: a later load of
that member, also through a getter whose body is seen, a copy the compiler
defines or a structured binding, is it again, and a load of another member,
the record's own storage, isn't; what a constructor or a member function
keeps of it (Rule R) is in the record as a whole. Such a record uses it where it is used or destroyed: a
call on it, a destructor that isn't trivial (seen, its body; not seen, it
uses what the record holds). One trivially destroyed and never used again
uses nothing of it, and so is an object returned by value. An awaiter
keeps what it holds while the coroutine is suspended; one that can't hold a
pointer, a reference or a view keeps nothing. A copy or a move assignment the compiler defines copies as the copy
or move constructor does, member by member: ``Info.m_User = User`` is
``CInfo Info{User}``. What a function or a constructor keeps of what it is
given is told by its body, before the first suspension too; of one whose body
can't be seen, also through a pointer to a function or a member function or
any other callee, by its function type, only its result, the object it makes
or is called on by a member function that isn't const (a const call operator
of a function object keeps nothing in it), and what its other arguments given
by reference or pointer to what isn't const refer to keep it, each when its
type can hold a pointer, a reference or a view, not when it holds
only values and owners, ``co_return COpaque(fg_Move(Actor));`` or ``CGuard
Guard(Value);`` of a class without members, and never an owner whose copy
keeps what it owns (``shared``, ``sharedbuffer``), a weak owner or a handle
given by reference, which it copies, ``co_return CConnection(fg_Move(Actor))``
of ``CConnection(TCActor<CConnectionActor> const &)`` also when it holds a
``void *``; a body that can be seen tells what it keeps of an owner given by
reference too, ``m_Text(_pPage->m_Text, 64)`` a part of what it owns. A
constructor whose parameter states that it keeps it (``DMibKeepsArgument``)
keeps it in the object it makes as a whole, whatever its members are, which
uses it where it is used or destroyed: ``CGuard Guard(Value);`` of
``CGuard(DMibKeepsArgument int const &)`` with ``~CGuard()`` is reported. A function that returns a ``TCFuture`` keeps nothing. What a body
that can't be seen keeps elsewhere, a static or a registry, isn't reported, a
known miss, unless its parameter states that it keeps it
(``DMibKeepsArgument``): ``fg_SaveActor(&Actor)`` of ``void
fg_SaveActor(DMibKeepsArgument TCActor<> const *_pActor)`` keeps the capture
past the call, reported. A result is judged by the type the promise stores, the ``T`` of
the ``TCFuture<T>``, not by what ``co_return`` gives it: one that can't hold a
pointer, a reference or a view keeps nothing; one the promise makes from what
it is given, of another type, in a forwarding ``return_value``, keeps it by
its type, as a constructor that can't be seen. What a lambda coroutine's
result keeps of what its captured owners own is alive when the result holds
by value a keeper of it, by type as reference capture tells
(:doc:`coroutine-reference-capture`), of an anchor of the borrow, every
object type on its derivation, the result expression and the whole
expression where the result is given what it holds, so of what an owner
owns where it is dereferenced, ``Result.m_pValue = &pPage->m_Value;``; the
captures themselves live in the closure, which no keeper keeps. What a
lambda coroutine captures by copy is, in its body, what it copies where the
closure is made, so a keeper made of one capture keeps only what that
capture's own value owns: ``CReadResult{pOther, CStrSpan(pPage->m_Text,
64)}`` of ``[pPage, pOther]``, two owners each given its own
``fg_ReadPage()``, is reported, also where a constructor of the result whose
body can be seen makes the view of one and keeps the other,
``CReadOther(pPage, pOther)``. A view the result is made of from a temporary
of the body, by a conversion that keeps it by reference (a constructor of the
view that takes it by reference, whose body can't be seen or keeps it), refers
to what is gone once the coroutine returns, however the lambda is run:
``co_return CText(Text);`` into a ``TCFuture<CStrSpan>`` made by
``TCStrSpan(CText const &)`` is reported at the ``co_return``. Six misses are known: a keeper that owns
a different object of a fitting type whose value can't be told (two
parameters), a member of a record read through a pointer to the record,
``CPlain *pResult = &Result; co_return pResult->m_pValue;``, a record that is a member of the object given the address of a
capture, ``m_Record.m_pValue = &Value; co_return m_Record;``, a record
captured by value given the address of another capture, ``Record.m_pValue =
&Value; co_return Record;``, an awaiter whose type can't hold a pointer, a
reference or a view (list its type in ``ViewTypes`` to have it checked), and
what a body that can't be seen keeps elsewhere, aren't reported. An owner
released or reassigned between the borrow and the result, a member of a
record set through a pointer to the record, and a parameter of the lambda
held by value given the address of a capture are reported. Handles, like ``TCActor`` and ``TCPromise``, are copied by what they
are given to, and so is what is given to them, like the arguments of an actor
call. What ``co_return`` gives outlives the call, so it must be a value too,
also in a coroutine that doesn't suspend, and so must the result it is stored
as: ``co_return &Value``, and ``co_return Text`` of a view made of a capture
into a ``TCFuture<CStrSpan>``, are reported. A view the lambda captures by
copy, a copy of it, ``co_return Text;``, and a pointer it holds or a getter of
it gives, ``co_return Text.f_GetStr();``, point where the view does, not into
the closure, so they are values (unless it is an init capture of a temporary,
``[Values = {1, 2}]``, whose array is a temporary of the full expression
that makes the closure); what a function or a
constructor whose body can't be seen makes of a capture,
``CStrSpan Span = fg_SpanOf(Text);``, can refer to it. A template is checked as each of its instantiations makes it,
and one that isn't instantiated isn't checked. Of a generic lambda, a call
of its call operator is checked by the specialization it runs,
``fTask.operator()<false>()`` by the one whose ``if constexpr
(t_bAsync)`` leaves out the suspension, and what else its closure is given
to by every specialization, any of which that can run. A direct call is reported only
of a temporary closure or one in a local variable: a closure given as a
parameter, ``_fFunction(1)``, or held elsewhere, in a member,
``State.m_Function()``, or through a pointer, ``(*pFunction)()``, like a
function wrapper holds it, is checked where it is given.

This replaces the runtime check of Malterlib's safe-check builds, which
reports such coroutines when they suspend.

Lambdas without captures, lambdas with an explicit object parameter taken by
value, whose copy of the closure lives in the coroutine frame (unless what
they return refers to it, also when called as ``Task.operator()()``), and
``TCUnsafeFuture`` lambdas are not reported.

A lambda whose introducer comes from a macro, like the ``[&] ()`` of
``DMibTestCategory("Name") % [&] () { ... }``, is reported where the macro is
used, in the code that writes the rest of the lambda.

Where what the result keeps can't be told, past what provenance follows, only
what can give it what refers to a capture counts, its storage given on as it
is or a value that can hold a pointer, not a number given by value,
``fg_GetName(g_aNames, iName)``, nor a condition, ``bUseCache ?
fg_CachedName() : ...``.

A local record returned by name carries what is put in its members, and a
copy of a record the closure holds by value, which the compiler makes member
by member, ``CPlain Copy = Record; co_return Copy;``, refers to what each
member of it was given: of a capture ``[Record]`` made with ``CPlain
Record{&g_Value}``, to static storage, which isn't reported; of a record given
the address of a capture, ``CPlain Local{&Value}; CPlain Copy = Local;``, to
the closure, which is:

.. example-before
   struct CResult { int const *m_pValue; };
   TCFuture<void> fg_Example()
   {

.. example-after
     co_return {};
   }

.. code-block:: c++

  co_await fg_CallSafe  // warning
    (
      [Value = 1]() -> TCFuture<CResult>
      {
        CResult Result{};
        Result.m_pValue = &Value;
        co_return Result;
      }
    )
  ;

Nothing is reported in a translation unit with an error that stops it from
compiling: its control flow isn't built, and what the errors leave can't be
relied on.

.. example-check

  struct CPage
  {
    int m_Value = 0;
  };
  struct CResult
  {
    TCSharedPointer<CPage> m_pPage;
    int const *m_pValue;
  };
  struct CPlain
  {
    int const *m_pValue;
  };
  struct CIdAwaiter
  {
    CIdAwaiter(int const *_pValue);
    bool await_ready();
    void await_suspend(std::coroutine_handle<> _Handle);
    int await_resume();
    unsigned long m_Id;
  };
  int g_Value;
  TCSharedPointer<CPage> fg_ReadPage();
  void fg_Register(int const *_pValue);
  TCFuture<void> fg_Timeout(double _Seconds);
  TCFuture<void> fg_Direct(int _Value)
  {
    co_await [=]() -> TCFuture<int> // warning: called directly, uses a capture after a suspension
      {
        co_await fg_Timeout(1.0);
        co_return _Value;
      }
      ()
    ;
    co_await [=]() -> TCFuture<int> // fine: uses its captures only before its first suspension
      {
        int Copy = _Value;
        co_await fg_Timeout(1.0);
        co_return Copy;
      }
      ()
    ;
    co_await []() -> TCFuture<int> // fine: no captures
      {
        co_await fg_Timeout(1.0);
        co_return 0;
      }
      ()
    ;
    co_return {};
  }
  TCFuture<void> fg_Released(TCSharedPointer<CPage> _pPage)
  {
    co_await fg_CallSafe // warning: the owner is replaced between the borrow and the result
      (
        [pPage = _pPage]() mutable -> TCFuture<CResult>
        {
          int const *pValue = &pPage->m_Value;
          pPage = fg_ReadPage();
          co_return CResult{pPage, pValue};
        }
      )
    ;
    co_await fg_CallSafe // fine: the result keeps the owner of what it borrows
      (
        [pPage = _pPage]() -> TCFuture<CResult>
        {
          co_return CResult{pPage, &pPage->m_Value};
        }
      )
    ;
    co_await fg_CallSafe // clean: a known miss, a keeper of another object of a fitting type
      (
        [pFirst = _pPage, pSecond = fg_ReadPage()]() -> TCFuture<CResult>
        {
          co_return CResult{pFirst, &pSecond->m_Value};
        }
      )
    ;
    co_return {};
  }
  TCFuture<void> fg_Records()
  {
    co_await fg_CallSafe // warning: a member of a record set through a pointer to the record
      (
        [Value = 1]() -> TCFuture<CPlain>
        {
          CPlain Result{};
          CPlain *pResult = &Result;
          pResult->m_pValue = &Value;
          co_return Result;
        }
      )
    ;
    co_await fg_CallSafe // warning: a parameter held by value given the address of a capture
      (
        [Value = 1](CPlain _Record) -> TCFuture<CPlain>
        {
          _Record.m_pValue = &Value;
          co_return _Record;
        },
        CPlain{}
      )
    ;
    CPlain Record{&g_Value};
    co_await fg_CallSafe // fine: a copy of a captured record whose member points to static storage
      (
        [Record]() -> TCFuture<CPlain>
        {
          CPlain Copy = Record;
          co_return Copy;
        }
      )
    ;
    co_await fg_CallSafe // warning: a copy of a record given the address of a capture
      (
        [Value = 1]() -> TCFuture<CPlain>
        {
          CPlain Local{&Value};
          CPlain Copy = Local;
          co_return Copy;
        }
      )
    ;
    co_await fg_CallSafe // clean: a known miss, a member read through a pointer to the record
      (
        [Value = 1]() -> TCFuture<int const *>
        {
          CPlain Result{&Value};
          CPlain *pResult = &Result;
          co_return pResult->m_pValue;
        }
      )
    ;
    co_await fg_CallSafe // clean: a known miss, a record captured by value
      (
        [Value = 1, Record = CPlain{}]() mutable -> TCFuture<CPlain>
        {
          Record.m_pValue = &Value;
          co_return Record;
        }
      )
    ;
    co_await fg_CallSafe // clean: a known miss, what a body that can't be seen keeps elsewhere
      (
        [Value = 1]() -> TCFuture<void>
        {
          fg_Register(&Value);
          co_return {};
        }
      )
    ;
    co_await [Value = 1]() -> TCFuture<int> // clean: a known miss, an awaiter whose type can't hold a pointer
      {
        co_return co_await CIdAwaiter(&Value);
      }
      ()
    ;
    co_return {};
  }
  struct CApp : CActor
  {
    CPlain m_Record;
    TCFuture<void> f_Member()
    {
      co_await fg_CallSafe // clean: a known miss, a record that is a member of the object
        (
          [this, Value = 1]() -> TCFuture<CPlain>
          {
            m_Record.m_pValue = &Value;
            co_return m_Record;
          }
        )
      ;
      co_return {};
    }
  };

``DMibRunsGivenFunctionInPlace`` on a callable parameter says that the function
calls the callable it is given only before it returns and keeps no copy of it.
It is verified in the annotated function's own body: the callable, as it is or
through a recognised move or forward, may only be called, or given to a
parameter declared the same; storing it, returning it, copying it into a local
or a closure that leaves, capturing it by reference in a lambda that isn't
called in place, or giving it to any other parameter is reported where it is
done. A function of ``InPlaceCallees`` that gives the callable back
(``std::for_each``) gives the same callable: called or dropped it is fine,
stored or returned it is reported. A closure written at an argument bound to such a parameter is judged by
:doc:`malterlib-actor-phase <actor-phase>`'s entries rule as a lambda called in
place there: its captures of the caller's locals keep what they hold, unless
something in the caller or the closure can remove from the collection the entry
came from. A function whose result type has a promise, a ``TCFuture``, may be a
coroutine by its declaration, which returns at its first suspension: this
annotation and ``DMibRunsHeldFunctionsInPlace`` are credited, and verified, of it
only when it is declared ``DMibNotCoroutine`` (:doc:`malterlib-actor-phase
<actor-phase>`), and reported at the parameter when it isn't.

.. code-block:: c++

  template <typename tf_CFunction>
  bool fg_Visit(int _X, DMibRunsGivenFunctionInPlace tf_CFunction &&_fOnValid) // fine: only called
  {
    if (_X)
      _fOnValid(_X);
    return _X != 0;
  }
  template <typename tf_CFunction>
  bool fg_VisitKeeps(int _X, DMibRunsGivenFunctionInPlace tf_CFunction &&_fOnValid)
  {
    static tf_CFunction s_fKept = _fOnValid; // reported: a copy kept after it returns
    return _X != 0;
  }

For both annotations the explicit opt-out is a call of a function declared
``DMibDropsAnnotation``, ``fg_Unannotated``: ``fg_TakeRef(fg_Unannotated(_f))``
gives the callable on without the annotation, and isn't reported.

Options
-------

.. option:: SafeCallees

   Semicolon-separated list of the functions, member functions and types that
   keep a closure alive while they run it, which the closures may be given
   to, matched by name. A declaration ``DMibKeepsGivenFunction`` is credited
   instead from the declaration a call resolves to (a function, a
   constructor, an operator, or a class for its constructors and operators;
   an instantiation as its template, or the partial specialization it
   instantiates), as its first declaration states it (one stated only on a
   later declaration is reported and credits nothing), given the closure as
   the argument of the parameter it keeps (not through ``...``); a name
   listed here, or one the checks know by name (``fg_CallSafe``, the
   dispatches, ``f_Bind``, ``f_Invoke``, ``f_DispatchWithReturn``, the actor
   handles), is judged by its name first, so declaring it so changes no
   report; a declaration that comes from a specialization the user wrote (an
   explicit specialization, a partial specialization, a member class, a
   non-template member, a member template specialized for one instantiation
   of its class) only when it is declared so itself
   (also a constructor or an operator explicitly specialized for one
   instantiation of a class declared so, which is then verified like a
   function; the verification asks the credit's own test of what the class
   form covers, also for an ``operator =`` in C1), and aggregate initialization of a
   class declared so not at all, which runs no constructor. An override must be declared so as
   what it overrides is, which is reported otherwise.

   Which parameter is the callable it keeps is stated by the declaration:
   ``DMibKeepsGivenFunction`` on a parameter names that one; on the function
   it names the one parameter that can hold a callable (of a template
   parameter type, a function pointer or reference, or a class with a call
   operator found by member lookup, inherited or a template one, like a
   ``TCFunction`` or a ``TCActor``; a parameter pack never counts), told on
   the declaration, of an instantiation on its own types (a parameter whose
   type depends on a template parameter, like ``TCFunction<TCFuture<R> ()>``,
   whose call operator is in a partial specialization, is decided there); a
   specialization of a class template by the instantiated class, with its
   bases, when the translation unit has one, and else by the template and its
   partial specializations, failing closed (a base it can't follow counts as
   callable), so a declaration can get the report of none or several in one
   translation unit and not in another. A parameter of a class that is
   incomplete in a translation unit can't hold a callable there, since no
   closure can be given to it where its class is incomplete; where the class
   is complete and callable, the declaration is reported and nothing is
   credited. On
   a function with none or several such
   parameters, like one given an actor handle beside its closure, the
   annotation is reported where it is: put it on the parameter. Only a
   closure given as the argument of that parameter is credited at a call, so
   the forwarded arguments of ``fg_CallSafe``, and an actor handle beside the
   closure, are not; of a constructor or an operator of a class declared so,
   each parameter that can hold a callable, by the same one routine, a
   parameter pack never (a closure in the forwarded pack is neither credited
   nor vouched for), and the object operand of an operator never, however
   declared (an explicit object parameter too); ``DMibKeepsGivenFunction``
   on an object operand is a misuse reported at the declaration that keeps
   nothing, the object operand is never what a name vouches for either,
   whatever class is listed, and a function that merely has an annotated parameter never
   falls under the class form's rule; of a non-member operator template whose
   first parameter's type is dependent, "none or several" is decided on each
   instantiation; the class form covers every
   operator whose object
   operand (the left operand, or the object of ``operator()`` and
   ``operator[]``) is of a class declared so, member or not (a hidden friend,
   a free function), as the name rule covers them for a listed class, in the
   verification and the credit alike. The report of none or several is given on the
   instantiation also when the template has a separate definition, or is an
   out-of-line member of a class template.

   The class form is an axiom about the objects of the class: an object of
   a class declared so keeps the callable it was constructed from, or given
   by ``operator =`` or an operator, alive for as long as what the object
   starts from it runs, wherever the object lives and also across its own
   destruction (a local keeper, a temporary), so a constructor taking the
   callable vouches wherever the constructed object goes (C1(b)); a copy or
   move constructor of the class copies a keeper and doesn't vouch for a kept
   parameter that is itself of the class; a parameter of the keeper's own
   class is never one of the class form's kept parameters, so the copy and
   move constructors, and a constructor of a class declared so with exactly
   one parameter, of its own class, given exactly that one argument (a
   forwarding constructor template chosen for a keeper), are looked through;
   the class form is judged by the code that runs (an inherited constructor
   is its base's, an explicit specialization has only its own annotation),
   in the same order for a copy or move constructor: its own declaration,
   then the class form, then nothing vouches; the first operand of a
   non-member binary operator is its object operand whatever its type, never
   kept;
   whether what is let go is a keeper is decided once, at the origin: the
   class of the kept parameter itself, before any copy, slicing or
   conversion, declared ``DMibKeepsGivenFunction`` or derived from such a
   class (a derived keeper, another specialization of the keeper template);
   a keeper given to a constructor of a class declared so is a copy whatever
   the parameter's type (also a base taken by value), looked through;
   a callee whose own parameter is declared kept, in the function or the
   parameter form (also an ``operator =`` so declared on a class that isn't a
   keeper), vouches whatever it is given; only then the class form, which
   never vouches for a keeper, the one test of every C1 path; an actor call
   vouches only by its target parameter itself declared kept, never by the
   class form, in every form the argument binder models (``Actor(&C::f,
   ...)``, ``Actor.f_Bind<&C::f>(...)``, ``f_BindByValue``), and only when the
   bound call is a temporary of its full expression (awaited, a member
   function or conversion of its own called on it, which runs it there, or
   a discarded expression statement; not the value of a statement
   expression, nor the right side of an assignment, ``_H.m_Bound =
   Actor(...)``, which keep it, nor an argument of a free or static
   function whose parameter can keep it by its declaration: by value, an
   rvalue or forwarding reference, not declared
   ``DMibRunsGivenFunctionInPlace``; a reference to const keeps it only when
   declared ``DMibKeepsArgument``) or copies
   its arguments: a bound call kept as itself, ``auto Call = Actor(&C::f,
   _f); return Call;`` or returned from an ``auto`` function, holds a
   reference to the keeper's own parameter and lets it go, also kept in
   an object whose type holds it or can refer to it, returned from an
   ``auto`` function as ``Actor(&C::f, fg_Move(_f)) % "Failed"`` (a
   ``TCFutureWithExceptionTransformer``), a ``TCFuturePack`` or a
   ``.f_Wrap()``, while ``return (Actor(&C::f, fg_Move(_f)) %
   "Failed").f_Dispatch();`` runs it there; the listed
   ``f_DispatchWithReturn`` alike; an actor call the binder can't bind (a
   target not written ``&C::f``, not a member of an actor class, or that
   can't be told) vouches for nothing, the name rule of ``TCActor`` and its
   forms never applying to an actor call (the call operator and the binder
   forms of the handle; another operator or member function of its class,
   ``_Actor / fg_Move(_f)``, is judged by C1(d)): a copy or move ASSIGNMENT of a keeper doesn't
   vouch and its result isn't followed: the copy it makes is reported like a
   copy into a local, ``fg_Keeps(Local = _f)``. Every other constructor is judged as one that
   takes the callable. A verified annotation, in the
   function or the parameter form, on a function with no body of its own
   (defaulted or deleted) is a misuse reported at the declaration, credited
   nowhere.

   The body of a function declared so itself, or on a parameter, is verified
   like the other annotations (:doc:`malterlib-actor-phase <actor-phase>`),
   by a closed list, in each body clang made of it: of a template, each
   instantiation, never the template as written, so a template nothing
   instantiates isn't verified. The constructors and operators of a class
   declared so are trusted, not verified (the class annotation is a statement
   about the class, as its ``SafeCallees`` entry was). Only the parameter it
   keeps is verified, and may only be:

   1. given on, as it is or through a recognised move or forward (as clang
      knows the standard's, or by the MoveFunctions and ForwardFunctions
      options), also copied or moved into a by-value parameter, to a callee
      whose declaration vouches, and nothing else: (a) the kept parameter of
      a function declared so; (b) a constructor or ``operator =`` of a class
      declared so (the class whose code runs: of a constructor reached
      through ``using Base::Base`` the base); (c) a name still listed here
      (or hard-coded), in exactly
      the argument position the name rule credits for that name (of
      ``fg_CallSafe``, ``f_Invoke`` and ``f_DispatchWithReturn`` the first,
      of a dispatch the function it dispatches), decided by the name alone,
      only when the name is on the shared ``SafeCallees`` list of the options
      file and on this check's own effective list (``fg_CallSafe`` removed
      here, by ``malterlib-coroutine-lambda-call.SafeCallees``, vouches for
      nothing; a name added here alone doesn't vouch; the per-check edits in
      the other crediting checks aren't seen); (d) an operator (``/``, ``>``, ``%`` and the
      like) only when the class that declares the operator is declared so
      or still listed (of an operator inherited from a base, the base) (``Scope % fg_Move(_f)``); (e) an actor call
      ``Actor(&C::f, ...)`` only when the parameter of ``f`` that receives
      it is itself declared ``DMibKeepsGivenFunction``, or ``f`` is the
      still-listed ``f_DispatchWithReturn`` and it is the function it runs,
      not an argument it forwards. A closure written directly into such an
      actor call is judged by the credit side's own, older actor-call rules,
      which can report it although the verification vouches for the same call
      through a kept parameter: stated, not a defect. The credit side's leniencies for
      ordinary closures (any ``operator /`` or ``operator >`` being safe, an
      actor call's target being a coroutine by its body, the target's
      parameter having another type) never vouch here, and no target body is
      read for this verification;
   2. of a coroutine (a definition whose body is a coroutine) the kept
      parameter must be held by value, decided on the instantiation: one
      taken by reference, also a forwarding reference, is reported at the
      parameter, since the coroutine can suspend before it hands it on; so
      in a coroutine that takes it by value, called and awaited in one
      expression, ``co_await _fFunction(...)`` (also through a recognised
      move, or ``.operator()`` of it, not ``->operator()`` through a pointer
      to it), where what is awaited is of one of the types of
      ``FutureTypes``.

   Anything else is reported where it is: called and let go,
   ``return _fFunction()``, called and awaited in two statements, a local
   alias, a conditional, an address (which isn't a move), handed into
   ``...``, captured by a lambda that isn't called in place (a lambda called
   in place is judged through its captures) or by an Objective-C block (never
   called in place), stored, or given to what doesn't
   vouch. When correct code is reported, declare what it is given to
   ``DMibKeepsGivenFunction``, or call it through ``fg_CallSafe``. Deliberate
   limits: the await is taken to wait for what it awaits (an
   ``await_transform`` that doesn't is a limit), and moving or copying a
   callable is taken to give that callable (a move constructor that does
   something else is a limit), when nothing beyond it is passed: a copy
   constructor given a written argument past the copied one, ``CRef(_f, 1)``,
   is judged as any other constructor. Not followed: what a function declared so, or
   listed, does with it in turn
   beyond its own verification, and what a listed name does. For crediting a
   closure (not for this verification, where only (d) above counts), calls
   of ``operator /``, like ``g_Dispatch / Lambda``, and of ``operator
   >``, like ``Future > Lambda``, are always safe, except of a scope exit,
   ``g_OnScopeExit / Lambda``, also ``g_OnScopeExitWithException``, which calls
   it and then destroys it. None are built in; the Malterlib options file (:doc:`/clang-tidy/MalterlibOptionsFile`) adds Malterlib's, like `fg_CallSafe`, `fg_Dispatch` and `TCActorFunctor`, for every check that looks at what a closure is given to.

.. option:: FutureTypes

   Semicolon-separated list of the futures a function declared
   ``DMibKeepsGivenFunction`` may await the result of its callable as, in the
   coroutine that holds it (``co_await _fFunction()``). None are built in; the
   Malterlib options file adds ``TCFuture``, ``TCFutureWithFlags`` and
   ``TCUnsafeFuture``.

The options `Engine` and `NewEngineRules`, which chose between the
annotation rules' old and new engines, were removed with the old engine: every
rule is verified by one engine. A configuration that still sets either is
reported as a configuration error naming the option, and the check runs as it
does without it; remove the option from the configuration.
