.. title:: clang-tidy - Malterlib options file

The Malterlib options file
==========================

The Malterlib checks, ``malterlib-*``, know the names of the language and the
standard library that their analyses depend on, like ``std::move``, the
``begin`` of a range and ``std::span``. The names of Malterlib, like
``fg_Move``, ``fg_CallSafe`` and ``CStrPtr``, are in an options file that
Malterlib has, ``Malterlib/Core/ClangTidyOptions.yaml``, so a project that
uses Malterlib checks its code with the names of the Malterlib it uses.

A configuration that enables a Malterlib check must name the file in the
option ``malterlib.OptionsFile``, relative to the directory of the
configuration file. Each Malterlib module's ``.clang-tidy`` names it:

.. code-block:: yaml

  Checks: '-*,malterlib-*'
  CheckOptions:
    malterlib.OptionsFile: ../Core/ClangTidyOptions.yaml

and the ``.clang-tidy`` at the root of a project made with Malterlib does,
relative to the root:

.. code-block:: yaml

  CheckOptions:
    malterlib.OptionsFile: Malterlib/Core/ClangTidyOptions.yaml

A relative path is made absolute when the configuration file is read, by
clang-tidy, clangd and the plugin, so a configuration that another inherits
refers to the same file. One in the ``CheckOptions`` of a ``.clangd`` file is
relative to the directory of that file. One given on the command line, ``--config``, is
relative to the current directory, and so is the plugin's
``-fplugin-arg-malterlib-options-file=<path>``, which names the file instead
of the configuration. Without the option, or with a file that can't be read,
the checks report an error, which fails the run of clang-tidy and the compile
with the plugin.

The file is one YAML document, a mapping of option names, each once, to lists
of names, each written as a sequence or joined by ``;``:

.. code-block:: yaml

  MoveFunctions:
    - ::NMib::fg_Move
  malterlib-no-zero-bit-scan.CheckMacros: 'DMibCheck;DMibFastCheck'

A list edits the one built in: a name adds one, ``-Name`` removes one, and
``-*`` removes all those before it. A plain name, like ``MoveFunctions``,
applies to every check; one with the name of a check, like
``malterlib-no-zero-bit-scan.CheckMacros``, to that check only, after the
plain one. The ``CheckOptions`` of a configuration then edit the result the
same way, so a module can add a name without repeating the file, and a value
option, like ``MinimumNameLength``, of a configuration takes the place of the
one of the file. Of a configuration that inherits another's
(``InheritParentConfig``), its own come after the other's, also a plain one
after one with the name of a check, like clang-tidy's options.

The lists that the analyses of several checks share are of the translation
unit, which its checks analyze the same way, and only take the plain name. One
with the name of a check is an option of that check, where it has one, like
``malterlib-coroutine-lambda-call.SafeCallees``, which takes the edits of the
shared list and its own in the order above; ``--verify-config`` reports others
as unknown options. The shared lists, besides the options of each
check:

- ``MoveFunctions``, ``ForwardFunctions``, ``ExchangeFunctions``,
  ``SwapFunctions`` and ``CopyFunctions``: the functions that move, forward,
  exchange, swap or copy what they are given. Built in are ``::std::move``
  and ``::NMib::fg_Move``, ``::std::forward`` and ``::NMib::fg_Forward``,
  ``::std::exchange`` and ``::std::swap``. An entry is matched as written by
  ``malterlib-actor-phase``'s phase rule: a qualified one names that function,
  a plain one every function of that name (the configuration's trust: qualify
  the entries to rule that out); the other checks match by the plain name,
  a qualified entry's last component.
- ``SafeCallees``: what keeps a closure alive while it runs it, also of
  ``malterlib-coroutine-lambda-call``. None is built in. A function, constructor or operator declared
  ``DMibKeepsGivenFunction`` (also through its class, for its constructors
  and operators, or on the parameter it keeps) is credited from the
  declaration a call resolves to, not by its name, for the closure given as
  the parameter it keeps, and needs no entry here; an entry matched by name is
  credited as before.
- ``BlockingCallees``: the classes whose member functions run a closure to
  completion before they return. None is built in.
- ``ViewTypes``: the types that refer to data without owning it, also of
  ``malterlib-coroutine-reference-parameter``. Built in are ``std::span``,
  ``std::basic_string_view`` and ``std::initializer_list``.
- ``RemovingMethods``: the member functions that remove entries of a
  collection, also of ``malterlib-actor-phase``; one given only the constant
  0, ``f_SetLen(0)``, is taken to remove every entry. Built in are those of
  the standard library's containers.
- ``EntryUnlinkingMethods``: the member functions of a list that LINK an
  entry they are given, which unlinks it from whatever list holds it, each
  ``Class::Name=Index,kind``: the parameter ``Index`` is given the entry, by
  ``pointer`` or by non-const ``reference``; an overload whose parameter is of
  another kind (a copy, ``t_CData const &``) isn't one. Of
  ``malterlib-actor-phase``: such a call removes the entry from the member
  declared ``DMibActorEntries`` (or cleared with a ``DMibActorEntryCleared``
  pointer) it is obtained from, in the same expression or through unchanged
  locals, ``mp_Other.f_InsertAfter(mp_Items.f_GetFirst(), ...)``; not from the
  receiving list itself, a move within it; where that can't be told (a
  parameter), the parameter must be declared ``DMibUnlinksEntry``. A list's
  own removing functions (``f_Remove(entry)``, ``f_Extract(entry)``) are not
  linking: they are ``RemovingMethods`` (or declared ``DMibRemovesEntries``)
  and act on the receiving list only, whose entry the argument is by their
  contract. Built in are
  ``NMib::NContainer::TCLinkedList::f_InsertAfter=0,pointer`` and
  ``NMib::NContainer::TCLinkedList::f_InsertBefore=0,pointer``.
- ``EntryGivingMethods``: the member functions of a listed container whose
  result is an entry of it, or a reference, pointer or iterator to one (its
  lookups), each ``Class::Name`` (an operator by its spelling,
  ``Class::operator[]``), or ``Class::Name=key`` of one whose result is an
  entry's key. Of ``malterlib-actor-phase``: what such a function gives is an
  entry, not a view of the collection, but an entry's key given through a
  non-const pointer or reference is a view of the collection's representation
  (changing a key in place breaks its order); a function of a listed
  container on neither this list nor ``EntryAddingMethods`` (nor
  ``IteratorMethods``, nor a buffer owner's element access) that gives a
  reference or pointer through which something can be changed gives a view
  of the collection's representation. Built in are the framework's lookups,
  ``NMib::NContainer::TCMap``'s ``f_FindEqual``,
  ``f_FindSmallestGreaterThanEqual``, ``f_FindLargestLessThanEqual``,
  ``f_FindSmallest``, ``f_FindLargest``, ``f_FindAny``, and of the kind ``key``
  ``f_FindSmallestKey``, ``f_FindLargestKey`` and ``f_FindAnyKey`` (which ``TCSet``,
  ``TCMapWithPool`` and ``TCSetWithPool`` inherit),
  ``NMib::NContainer::TCLinkedList``'s ``f_GetFirst`` and ``f_GetLast``, and
  the standard library's ``find``, ``lower_bound``, ``upper_bound``, ``at``,
  ``front`` and ``back`` of its node-stable containers.
- ``EntryAddingMethods``: the member functions of a listed container that add
  an entry, each ``Class::Name=kind[,index]``: the kind ``entry`` when its
  result is the entry it added (then also an entry as of
  ``EntryGivingMethods``), ``none`` when it gives none; the parameter
  ``index``, counted from 0 (0 by default), is given the key it adds the entry
  by, of a container that has keys (``f_InsertWithHint=none,1`` of one given a
  hint first). Of ``malterlib-actor-phase``: an entry "added with" a fresh key
  is one such a function adds by that key. Built in are
  ``NMib::NContainer::TCMap``'s ``operator[]``, ``operator()``, ``f_Insert``
  and ``f_InsertOrAssign``, ``NMib::NContainer::TCSet``'s ``operator[]``,
  ``NMib::NContainer::TCLinkedList``'s ``f_Insert``, ``f_InsertFirst``,
  ``f_InsertLast``, ``f_InsertAfter``, ``f_InsertBefore`` and ``f_Push``, all
  ``entry`` with the key (where there is one) first, and the standard
  library's insertions of its node-stable containers.
- ``OwnerAccessMethods``: the member functions of an owner of ``OwnerTypes``
  (``shared`` or ``unique``) that give the object it owns, besides its
  ``operator*`` and ``operator->``, which always do, each ``Class::Name``. Of
  ``malterlib-actor-phase``: what such a function gives, without a body in the
  unit, is the owned object (one object however it is reached, for a removal
  by a fresh key and for the own object of a constructor or a phase); any
  other function of an owner gives what its body says, or, without a body,
  what can't be told (``f_GetFallback()`` may give another object). Built in
  are the standard library's ``std::shared_ptr::get`` and
  ``std::unique_ptr::get`` and the framework's
  ``NMib::NStorage::TCSharedPointer::f_Get`` and
  ``NMib::NStorage::TCUniquePointer::f_Get``.
- ``InPlaceCallees``: the functions, written outside the project (which can't
  be annotated), that run a callable they are given before they return and
  keep none, each ``Name[=Index[,Index]]``: the parameter(s) that run it (0
  when none is named); an entry is matched as written (a qualified one names
  that function). What is given there is run in place, as at a parameter
  declared ``DMibRunsGivenFunctionInPlace``: ``malterlib-coroutine-lambda-call``
  verifies a function declared so that gives its callable to one of them
  (``return std::apply(fg_Forward<tf_FFunctor>(_fFunctor), ...)``), and
  ``malterlib-actor-phase`` counts a closure given to one as called in place:
  one notion, the one place both ask. Built in are the standard library's
  ``::std::apply``, ``::std::invoke``, ``::std::invoke_r``, ``::std::visit``
  (the first parameter), and ``::std::for_each``, ``::std::for_each_n``,
  ``::std::find_if``, ``::std::find_if_not``, ``::std::any_of``,
  ``::std::all_of``, ``::std::none_of``, ``::std::count_if``, ``::std::sort``,
  ``::std::stable_sort``, ``::std::remove_if`` and ``::std::partition``
  (the third).
- An entry ``Class::Name`` of ``EntryGivingMethods``, ``EntryAddingMethods``,
  ``EntryUnlinkingMethods`` or ``OwnerAccessMethods`` names every overload of
  that name, unless an arity is given, ``Class::Name/Arity``: then only the
  overloads declared with that many parameters before a parameter pack that
  ends them (``std::map::try_emplace/1=entry`` is ``try_emplace(Key,
  Args...)``, ``std::map::try_emplace/2=entry,1`` the hinted
  ``try_emplace(Hint, Key, Args...)``, whose key is its second parameter).
  When several entries of ``EntryGivingMethods`` or ``EntryAddingMethods``
  name one function, the most specific decides (one with an arity over one
  without, then the longer qualified name; a leading ``::`` qualifies
  nothing more), never the order of the list; two that name it alike with
  kinds that mean different things (compared as read: ``=entry`` is
  ``=entry,0``) are a configuration error naming both (the check then takes ``key``, and of the adding entries
  ``none``). Of
  ``malterlib-actor-phase``'s phase rows a const member function never adds,
  whatever ``EntryAddingMethods`` says (a const ``operator[]`` is a lookup, an
  entry only by ``EntryGivingMethods``, where the framework's
  ``NMib::NContainer::TCMap::operator[]`` is built in); its default rule's
  insertion search reads the adding entries by name as before.
- ``FixedArrayTypes``: the classes that hold their elements in them, fixed in
  number, like a built-in array, whose elements are parts of what holds them,
  not entries that can be removed. Built in is ``std::array``.
- ``NodeStableContainers``: the containers whose entries stay where they
  are when other entries are added or removed, also of
  ``malterlib-actor-phase`` and ``malterlib-coroutine-actor-reference``: the
  classes ``DMibActorEntries`` may be written on (with the buffer owners of
  ``OwnerTypes``), whose functions the lists' trust decides. An entry is
  ``Name`` or ``Name=kind[,index]``: the kind says which template argument
  of the class is its element, what ``DMibActorEntryCleared`` and
  ``DMibActorEntriesOf`` must point to: ``map`` the mapped value (the second
  argument), ``set`` the key (the first), ``list`` the data (the first);
  ``index`` names another argument, counted from 0 (``TCPoolMap=map,2``). An
  entry without a kind has its element inferred, from the aliases the class
  declares (``value_type``, ``mapped_type``, ``element_type``) or else the
  names of its template parameters; a buffer owner's element is its first
  argument. A kind that is none of the three, or an index that isn't a
  number, is a configuration error, and the entry is ignored. Built in are
  the standard library's ``std::map``, ``std::set``, ``std::multimap``,
  ``std::multiset``, ``std::list`` and ``std::forward_list`` (without kinds)
  and the framework's ``NMib::NContainer::TCMap=map``,
  ``NMib::NContainer::TCSet=set``, ``NMib::NContainer::TCMapWithPool=map``,
  ``NMib::NContainer::TCSetWithPool=set`` and
  ``NMib::NContainer::TCLinkedList=list``; Malterlib's options file lists
  the five too.
- ``OwnerTypes``: the owners, each ``Type=kind``, also hand-written ones
  whose bodies can't tell that they own what they hold, by what keeps what
  they own alive, a property of the type and the operation, never of how the type is
  written: ``shared``, a copy and a move, counting references; ``weak``,
  nothing, referring to what a shared one owns; ``unique``, a move;
  ``buffer``, the data held in a buffer on the heap, which a move gives to the
  one moved to at the same address, and which one made of anything other than
  one of its own copies; ``sharedbuffer``, a buffer that copies share,
  counting references, and copy before they change it: a copy and a move keep
  it, one made of anything other than one of its own copies, and a member
  function that isn't const can give the one it is called on another. And
  ``pointer``, a pointer that refers to one object it doesn't own and is
  cleared when that object ends (``NMib::NStorage::TCAutoClearPtr`` and
  ``TCAutoClearPtrDebug``, built in): for malterlib-actor-phase's rows it
  holds nothing of what it points to (no container of holders; ending or
  clearing it removes nothing), its ``operator*``, ``operator->`` and
  ``OwnerAccessMethods`` accesses give the object it refers to, and a copy
  of it refers to the same object, as one of the ``shared`` and ``weak``
  kinds does; for every other rule it is no owner. A type
  of the ``buffer`` or ``sharedbuffer`` kind whose layout has room for its
  data, an array member, also of a base or of a member held by value, unions
  included, isn't one: moving it moves the data, like a ``TCVector`` with an
  inline or static allocator. An entry names a class or a template by its own
  name, which a type matches however it is written; an entry that names an
  alias registers nothing.
  ``malterlib-coroutine-reference-capture``,
  ``malterlib-coroutine-unsafe-this``, ``malterlib-coroutine-lambda-call``
  and ``malterlib-runs-to-completion`` tell by it, by type, whether what a
  closure, a result or the arguments of a call hold by value keeps alive what
  a pointer or reference into what an owner owns, or into an object, refers
  to (a keeper); ``malterlib-coroutine-actor-reference`` that a
  copy of a shared or weak one points to what the source does, and
  ``malterlib-coroutine-reference-parameter`` that a ``buffer`` or
  ``sharedbuffer`` one made of a view copies it. Built in are
  ``std::shared_ptr=shared``, ``std::weak_ptr=weak``,
  ``std::unique_ptr=unique``, ``std::vector=buffer`` and
  ``std::basic_string=buffer``; Malterlib's options
  file adds ``TCSharedPointer=shared``, ``TCWeakPointer=weak``,
  ``TCUniquePointer=unique``, ``TCVector=buffer`` and
  ``TCStr<CStrTraits_CStr*>=sharedbuffer``.
- ``SynchronousFunctionTypes``: the function objects that keep a callable and
  call it where they are called, on that thread, before the call returns, of
  ``malterlib-thread-local-storage`` and
  ``malterlib-coroutine-thread-local-reference``: a local or a temporary of
  one made of a closure or assigned it is an alias of that closure, whose
  uses are its own, and a call of it calls that closure; a local one holds
  the closure until it is assigned another callable or cleared, by a member
  function that can change it, has no parameters and gives nothing,
  ``f_Clear()``.
  Built in are ``std::function``, ``std::move_only_function``,
  ``std::copyable_function`` and ``std::function_ref``; Malterlib's options
  file adds ``TCFunction`` and its variants, not the actor functors, which
  run on an actor.
- ``ElementTypeAliases`` and ``KeyTypeAliases``: the names of the type
  aliases a collection declares what it holds by, and its key by, which the
  annotation checks' flow engine reads to tell what an owner
  holds: whether a key or an argument is plain data that can't give an
  element back. Built in are ``value_type``, ``mapped_type``,
  ``element_type``, ``CData``, ``CValue`` and ``CChar``, and ``key_type`` and
  ``CKey``: the standard library's spellings and Malterlib's (``TCStr``'s
  ``CChar`` makes a string plain data).
- ``ConstructionFunctions``: the functions that construct an object of a
  class with the arguments they are given, in code of their own, each
  ``Name=kind[,skip]``. The class is, by the kind: ``class``, what the result
  converts to, or the first template argument of the class of the result
  (``NMib::fg_Construct``); ``template``, the function's first template
  argument (``std::make_unique<T>``); ``pointee``, what its first argument
  points to (``std::construct_at``); ``alias:Name``, the member type ``Name``
  of the class the member function is called on
  (``std::vector::emplace_back=alias:value_type``). The arguments past the
  first ``skip`` are the constructor's; ``Name/Arity`` names the overloads
  with that many parameters declared before a trailing pack.
  malterlib-actor-phase (``DMibOwnActor``, and its phase rows: the call of
  that class's constructor with those arguments, generic code only where a
  constructor of the class is) and malterlib-actor-dispatch-this verify such a
  call as that construction, at the call; the construction inside it is its
  own. Built in are ``NMib::fg_Construct=class``,
  ``NMib::NConcurrency::fg_ConstructActor/0=template``,
  ``NMib::NConcurrency::fg_ConstructActor/1=template,1``,
  ``NMib::NConcurrency::fg_ConstructDistributedActor=template,1``,
  ``NMib::NConcurrency::CActorDistributionManagerHolder::f_ConstructActor/0=template``,
  ``NMib::fg_ConstructObject=template,1``, ``std::construct_at=pointee,1``,
  ``std::make_unique=template``, ``std::make_shared=template``,
  ``std::allocate_shared=template,1``, the ``emplace_back`` and
  ``emplace_front`` of ``std::vector``, ``std::deque`` and ``std::list``,
  ``std::vector::emplace=alias:value_type,1``,
  ``std::optional::emplace=alias:value_type`` and the ``try_emplace`` of
  ``std::map`` and ``std::unordered_map`` (``alias:mapped_type,1``).
- ``BuiltinTypes``: the types that the naming checks take as types of the
  language, like Malterlib's ``uint32``. Built in are those of the language.

The options of the checks are in the file too, by a plain name for all
checks that have one, or with the name of a check for that check only. None
of their built-in lists names Malterlib; Malterlib's options file has its
names:

- ``IteratorMethods`` and ``FreshKeyFunctions``, of
  ``malterlib-actor-phase`` (``FreshKeyFunctions`` also of
  ``malterlib-coroutine-actor-reference``): the member functions that give
  an iterator, which can remove the entry it is at, ``f_GetIterator*``, and
  the functions that make a key no other entry of a collection has,
  ``fg_RandomID``.
- ``KeptConstParameters``, of ``malterlib-actor-phase``: a boolean, off by
  default, whether parameters by reference or pointer to const are trusted by
  their declaration and checked in the callee; one of the check options takes
  the place of the one of the file.
- ``OtherActorDispatchers``, of ``malterlib-actor-dispatch-this``: the
  classes whose ``operator /`` dispatches a closure to another actor.
- ``FutureTypes``, of ``malterlib-coroutine-lambda-call``,
  ``malterlib-coroutine-unsafe-this`` and
  ``malterlib-coroutine-actor-reference``: the futures, whose destruction
  doesn't end what makes their results.
- ``AllowedMemberTypes``, of ``malterlib-continue-running-on-actor``;
  ``AllowedTypes``, of ``malterlib-parameter-ownership``; ``CheckPointers``,
  of ``malterlib-coroutine-reference-parameter``; ``AddressResultFunctions``,
  ``BitCastFunctions``, ``CastsAwayConstFunctions``, ``MemoryCopyFunctions``,
  ``ReadOnlyDeclarations`` and ``Enabled``, of ``malterlib-cast-away-const``;
  ``SmartPointerTypes``, ``SmartPointerHandleTypes``,
  ``FunctionObjectTypes``, ``IteratorTypes``, ``ValueWrapperTypes``,
  ``FlagTypes``, ``IgnoredNames``, ``NotFunctionTypes``,
  ``NotFunctionObjectTypes`` and ``OpaqueHandleTypes``, of
  ``malterlib-conceptual-prefix``; ``Functions``, ``CheckMacros`` and
  ``AssumeMacros``, of ``malterlib-no-zero-bit-scan``;
  ``LowerCaseFunctions``, ``LowerCaseFreeFunctions`` and
  ``MinimumNameLength``, of ``malterlib-function-naming``, and
  ``LowerCaseTypes`` and ``MinimumNameLength``, of
  ``malterlib-type-naming``; ``DeclarationFileExtensions`` and
  ``OutOfClassFileExtensions``, of ``malterlib-header-declarations-only``;
  ``ValueHolderTypes`` and ``SourceFirstTypes``, of ``malterlib-self-move``;
  ``WorkLimit``, of every check: each check's documentation tells what they
  are.
- ``DebugExclusions`` (``malterlib-actor-phase``,
  ``malterlib-coroutine-lambda-call``, ``malterlib-thread-local-storage``),
  ``DebugNoNamedOwnObject`` (``malterlib-actor-phase``,
  ``malterlib-coroutine-actor-reference``, ``malterlib-actor-dispatch-this``),
  ``DebugPhaseRows`` (``malterlib-actor-phase``),
  ``DebugEffects`` and ``DebugLowering``
  (``malterlib-thread-local-storage``): debugging output of the analyses,
  for their tests, read from the check options only: set in an options file
  each is an option no check reads, reported as such. ``DebugNoNamedOwnObject`` acts
  for the whole process: set for one of its checks, it turns the names off
  for the others that run in the same clang-tidy too.

- ``CallbackLookupFunctions``, of ``malterlib-coroutine-actor-reference``:
  the member functions whose calls look up again, ``f_FindEqual``. Built in
  is ``operator[]``.
- ``ThreadLocalFunctions`` (Malterlib's own accessors are declared
  ``DMibReturnsThreadLocal`` or ``DMibReturnsGivenThreadLocal`` instead, and
  aren't listed), ``ThreadLocalTypes``, ``ThreadLocalTemplates``,
  ``ThreadLocalScopeTypes`` and ``ThreadLocalHandlerTypes``, of
  ``malterlib-coroutine-thread-local-reference`` and
  ``malterlib-thread-local-storage``: what is thread-local data, like
  ``fg_ConcurrencyThreadLocal``, ``CConcurrencyThreadLocal`` and
  ``TCThreadLocal``, the scopes that keep it, ``CCurrentActorScope``, and
  the bases of those the coroutine runtime moves,
  ``CCoroutineThreadLocalHandler``. None is built in.
- ``ScopeExitHelpers``, of ``malterlib-thread-local-storage``: the helpers
  that make a local guard of a closure, ``g_OnScopeExit`` and
  ``fg_OnScopeExit``. An entry with a whole qualified name, of a class whose
  ``operator /`` makes the guard or of a function, ``::NMib::fg_OnScopeExit``,
  also says that making the guard doesn't run the closure, which anything else
  that makes one can, unless it is declared ``DMibKeepsGivenFunction``. Built
  in are the framework's own by those names.

These are all the options the file may have, one closed list
(``OptionsFileKeys`` in ``MalterlibOptions.cpp``): a shared list by its plain
name, an option of checks by its plain name or with the name of a check
that has it. An option of no list, also a misspelled one, or one with the
name of a check that has none of that name, is a configuration error, as is a
malformed entry of a ``Name=...`` list (``OwnerTypes`` ``Type=kind``,
``ConstructionFunctions`` ``Name=kind[,skip]``, ``EntryUnlinkingMethods``
``Class::Name=Index,kind``, ``EntryGivingMethods`` ``Class::Name[=key]``,
``EntryAddingMethods`` ``Class::Name=kind[,index]``, ``OwnerAccessMethods``
``Class::Name``, ``InPlaceCallees`` ``Name[=Index[,Index]]``): each is reported once, naming the file, its
line and the option or entry (``error: ... [clang-tidy-config]``, and
clang-tidy exits with an error), and the checks run on without it.

``--dump-config`` gives each list as it is, ``-*;Name;...``, which takes the
place of the one built in and of the options file when the configuration is
read again, with ``malterlib.OptionsFile`` and the shared lists, so the checks
of the configuration it gives find the same.

Stated facts
------------

Some of what the checks need to know can't be seen in the code they analyze:
what a body that can't be seen does, or what other code may do with a member.
Where the analysis can't tell a safe case from an unsafe one, it reports, and
the code states the fact with an annotation of
``Malterlib/Core/Source/Malterlib_Core_TidyAnnotations.h``,
``[[clang::annotate("malterlib-...")]]`` under clang and nothing for other
compilers. A fact is stated only where it is true of the code; the checks
then rely on it.

- ``DMibRunsGivenFunction`` (``malterlib-runs-given-function``), on a
  function, like ``fg_CallSafe``: it calls its first callable argument with
  its remaining arguments, and keeps both until the result of that call is
  done. The parameters of a closure given to it there are initialized from
  those arguments, so what a parameter held by value or by reference is
  given is what the call gives after the closure, ``fg_CallSafe([&Value =
  pOwner[0]](TCVector<int> _Kept) {...}, fg_Make<TCVector<int>>())``: a
  keeper made there of another object doesn't keep the borrow. Without it,
  what a function that doesn't call the closure where it is made gives its
  parameters can't be told, and a fitting keeper there keeps by type.
- ``DMibKeepsArgument`` (``malterlib-keeps-argument``), on a parameter: the
  function keeps the pointer, reference or view it is given beyond the call,
  ``void fg_SaveActor(DMibKeepsArgument TCActor<> const *_pActor)``, so what
  it refers to must outlive the call; of a constructor, the object it makes
  keeps it as a whole, whatever its members are, and uses it where the object
  is used or destroyed: a destructor that isn't trivial, seen or not, uses it,
  ``CGuard Guard(Value);`` of ``CGuard(DMibKeepsArgument int const &)`` with
  ``~CGuard()``. Of any other function, what it is given escapes to code that
  can't be seen, which can then write it, ``fg_Register(&View)``. Without it,
  a body that can't be seen keeps what its types can hold (Rule R): nothing
  past the call, and nothing in an object that has no member that can hold
  it.
- ``DMibSetByOwnClass`` (``malterlib-set-by-own-class``), on a pointer or
  reference member: it only points where the constructors and member
  functions of its class point it, also as the default member initializer,
  and an aggregate's initialization, of the class or of a class that holds it
  as a member, give it. What it points to is then where those point it, each
  value the class gives it, a null one nothing. Without it, what a pointer or
  a reference member points to can't be told, as other code can point it
  anywhere: what is read through it, of a record that isn't a local, is
  reported where its storage may be gone, a copy of a member record of the
  object that is read through it is a use of the object, and an owner made of
  what it points to, ``TCSharedPointer<CState>{m_pOther}``, doesn't keep the
  object. A local record's member is still what the function gives it, by an
  aggregate or a constructor's argument; what its class's own code gives it,
  a default member initializer or a null the constructor sets, needs the
  annotation too. The members of an owner of ``OwnerTypes`` and of a view of
  ``ViewTypes`` are told by those, not by this.
- ``DMibSetInConstructor`` (``malterlib-set-in-constructor``), on a member:
  only the constructors and the destructor of its class change it, as if it
  were const after its object is made. ``malterlib-coroutine-actor-reference``
  keeps what a coroutine looks up in it, held by value in the actor, across
  suspensions, as it does for a member that is const itself. Unlike the facts
  above, it is verified, as ``const`` would be: ``malterlib-actor-phase``
  reports what the compiler would reject for a const member outside a
  constructor or the destructor of its class on the object they make or end,
  and the defaulted operations that replace or move out what holds it. Not
  followed, as for a const member: a cast that takes const away, ending it or
  making it again in place, and writing its bytes.
- ``DMibActorEntriesOf(Member)`` (``malterlib-actor-entries-of``), on a
  collection member, a pointer member, or a pointer or reference parameter of
  a member function: it holds, or points to, entries of ``Member``, a member
  of the same object declared with ``DMibActorEntries``, like an intrusive
  free list of the entries a pool owns,
  ``DMibActorEntriesOf(mp_ConnectionPool)``.
  ``malterlib-coroutine-actor-reference`` keeps what is taken from it, or
  read from it, by ``Member``'s rules. It is verified:
  ``malterlib-actor-phase`` reports what is put in it, assigned to it, or
  given to it as an argument that isn't shown to be an entry of ``Member`` or
  null, and where it is changed or given away so that what is put in it can't
  be told, and a name that isn't a member of the class.
- ``DMibKeepsArgumentIn(Member)`` (``malterlib-keeps-argument-in``, beside
  ``malterlib-keeps-argument``, which its macro writes too), on a parameter of a
  constructor or a member function that is declared to be kept: it is kept in
  ``Member``, a member of the object or of a base of it, and in each other one
  that is named so, ``DMibKeepsArgumentIn(mp_pSchemaVersions)
  DMibKeepsArgumentIn(mp_Schema) ICSqlSchemaVersions const *_pSchemaVersions``.
  Without a name every member whose type can hold it is taken to have it, also one
  that can hold anything: what can be called, an interface behind a pointer or a
  reference, a class with an array of ``unsigned char`` or ``std::byte``, or a class,
  other than a listed container, with a function that is declared to keep what it is
  given of any type. An array of ``char``, or of other numbers, tells nothing alone:
  it is taken for a text or for numbers. ``malterlib-actor-phase`` (with
  ``KeptConstParameters``) reports a name that isn't a member of the class, and where
  the function itself puts the parameter, or a plain copy of it in a local, directly
  into another member, or into an element of an array that is one: by a member
  initializer, an assignment, also one of two values or a chain of them, or a call on
  that member whose parameter is declared to keep it. It doesn't tell yet of any
  other way: from the named member, through a pointer or a reference to the other, in
  a closure, by a call that declares nothing, by another function of the object, by a
  local that is assigned later, or a part of the argument. That these aren't reported
  doesn't say that they are right. The name of another parameter, for what is kept in
  the object that this one designates, is not read yet.
- ``DMibKeepsThis`` (``malterlib-keeps-this``), on an owner parameter of a
  member function, or a parameter that holds owners by value: it owns the
  object the function runs on. Without it, an owner parameter, also as what
  a parameter by reference refers to, keeps nothing of the object (``this``)
  where the function, or a closure it makes, uses the object after a
  suspension, as it may own another object of the class. An owner the body
  makes of ``this``, ``TCSharedPointer<CState>{this}`` or
  ``fg_ThisActor(this)``, needs nothing. A parameter paired with a pointer or
  a reference parameter it may own, ``fg_Read(CJob *_pJob,
  TCSharedPointer<CJob> _pKeep)``, keeps it by type, as before. On a member
  function, ``DMibKeepsThis TCSharedPointer<CState> f_Shared();``: what it
  returns owns the object it runs on, so an owner it gives, called on the
  object, keeps it. Without it, an owner a member function whose body can't
  be seen gives keeps nothing of the object, and neither does a member of
  another object, ``_pHolder->m_pState``, nor what a call that isn't on an
  object gives, ``fg_Other()``.
- ``DMibDistinct`` (``malterlib-distinct``), on a parameter: what it refers
  to, and what it owns, is no object that any other parameter of the
  function, or the object a member function runs on, refers to or owns. A keeper made of an annotated parameter, its
  value, what it refers to or its address, ``TCSharedPointer<CJob>{
  fg_Explicit(&_Other)}`` or ``CReadResult{_pOther, &_pJob->m_Value}``,
  then doesn't own what another parameter's borrow is derived from, nor a
  keeper made of another parameter what an annotated one refers to. Without
  it, two parameters of one type may be the same object, and a fitting
  keeper made of one keeps what the other is or owns by type.
- ``DMibReturnsNew`` (``malterlib-returns-new``), on a function: it gives
  back an owner of an object it makes each time it is called, which no other
  owner owns, ``DMibReturnsNew TCSharedPointer<CJob> fg_MakeJob();``. What
  two of its calls give, or one of its calls and an owner made before it, are
  different objects, so a keeper of one doesn't keep what the other owns.
  Without it, what a function whose body can't be seen gives back may be what
  another of its calls gives, ``fg_CurrentJob()``, and a fitting keeper made
  of one keeps what the other owns by type; a factory whose body is seen is
  told by its body.
- The declarations of ``DMibActorEntries`` collections (verified by
  :doc:`malterlib-actor-phase <checks/malterlib/actor-phase>`, sections 7 and
  8): ``DMibEntryContainer(Parameter)`` and ``DMibEntryIterator`` on a class;
  ``DMibRemovesEntries``, ``DMibGivesEntry``, ``DMibGivesEntryKey``,
  ``DMibGivesView``, ``DMibAddsEntry``, ``DMibKeepsEntries`` and
  ``DMibKeepsEntriesIf(Condition)`` (``malterlib-keeps-entries-if``) on a member
  function; ``DMibUnlinksEntry`` and ``DMibRemovesEntries`` on a parameter,
  ``DMibKeepsEntries`` on a reference parameter;
  ``DMibEndsArgument``, ``DMibMovesFromArgument``, ``DMibConstructsInPlace``
  and ``DMibForwardsArgument`` on a parameter (or a member function, for its
  object); ``DMibFreshStorage`` on a function; ``DMibReplacesHeldValue`` on a
  member function that ends or replaces a value its object holds by value;
  ``DMibEndReadsNothing`` on a destructor that reads nothing through what its
  object refers to;
  ``DMibActorEntryKey(Member)`` on
  a variable, parameter or member holding an Owner collection's key; and
  ``DMibDropsAnnotation`` on an identity function (``fg_Unannotated``). Each
  says what the code does; the rule judges each call by it, never the body:
  a function declared to add, give or keep entries that removes one isn't
  reported. ``DMibActorEntryKey(Member)`` isn't verified either: what is given
  to such a variable, parameter or member must be the key of an entry that the
  code added.

Verified and crediting checks
-----------------------------

The annotations of the Malterlib checks are verified by one check each and
credited by others from their declarations alone: ``DMibSetInConstructor``,
``DMibActorEntries``, ``DMibActorEntriesOf``, ``DMibStaticStorage`` and
``DMibReturnsPart`` by ``malterlib-actor-phase``, ``DMibKeepsGivenFunction``
by ``malterlib-coroutine-lambda-call`` (a name vouches in a keeper's body
only when it is on the shared ``SafeCallees`` list and on that check's own
effective list: a removal in ``malterlib-coroutine-lambda-call.SafeCallees``
stops it vouching, an addition there doesn't start it; the per-check edits
in the other crediting checks aren't seen by the verification), and
``DMibReturnsThreadLocal`` and ``DMibReturnsGivenThreadLocal`` by
``malterlib-thread-local-storage`` (under that check's own effective
``ThreadLocalFunctions`` list: with different per-check lists, an annotation
on a function that list names isn't verified, though a crediting check whose
list doesn't name it credits it). A configuration that enables a crediting
check without the verifying one credits annotations nothing verifies.

Fix-its
-------

The fixes of the Malterlib checks are experimental, and the checks attach
them only when the option ``malterlib.FixIts`` is true in the
``CheckOptions`` of a configuration: a ``.clang-tidy`` or ``.clangd`` file, or
``--config``, where ``InheritParentConfig: true`` keeps the configuration of
the files:

.. code-block:: console

  clang-tidy --fix --config="{InheritParentConfig: true, CheckOptions: {malterlib.FixIts: true}}" Source.cpp

It is false by default, and the checks then report the same warnings and
notes and produce no fix, so ``--fix`` changes nothing and a tool that
applies the fixes ``--export-fixes`` writes applies none of theirs. It applies
to every Malterlib check, not to one, and isn't read from the options file.
With it on, a fix can produce code that doesn't compile where its edits would
have to agree with others across declarations, macros or diagnostics
suppressed with ``NOLINT``. The plugin offers no fixes either way.

The version of the checks
-------------------------

The compiler, clang-tidy and clangd of the fork that has the Malterlib checks
predefine ``__malterlib_tidy_version__``, the version of the checks, which is
raised when a check stops reporting what code worked around. Code that works
around a limit of an older version can tell it is no longer needed:

.. code-block:: c++

  #ifdef __malterlib_tidy_version__
  #	error "Remove the NOLINTs this file needs only with checks before version 1"
  #endif
