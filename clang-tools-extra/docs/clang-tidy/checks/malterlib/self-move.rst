.. title:: clang-tidy - malterlib-self-move

malterlib-self-move
===================

Finds move assignments whose source isn't another object than the target: an
object that is moved into itself, and a source that is in what the target's old
value owns, which the assignment can end before it reads the source. The
framework's assignments take the source to be another object. That is checked
only in builds with checks: in others a pointer or a container that is moved
into itself ends up empty, and a variant, an async result or a function object
reads a value after its end.

.. code-block:: c++

  Value = fg_Move(Value); // warning: moved into itself
  m_Value = fg_Move(this->m_Value); // warning
  *this = fg_Move(*this); // warning

  CValue &Same = Value;
  Value = fg_Move(Same); // warning: another name of it

  TCUniquePointer<CNode> pNode;
  pNode = fg_Move(pNode->m_pNext); // warning: the old node owns the source

  // Fixed: the source is taken out first
  auto pNext = fg_Move(pNode->m_pNext);
  pNode = fg_Move(pNext); // fine

Only an assignment that moves is asked: its operator takes what it is given by
an rvalue reference to non-const. A construction, ``CValue New =
fg_Move(Value)``, makes a new object, so it has no such case. Copies aren't
asked: the framework's take the source first, ``pNode = pNode->m_pNext``. Nor is
a trivial assignment, which leaves an object that it copies into itself as it
was.

What the two sides name is told from the body that the assignment is written in:
a variable, ``this``, members, bases, elements of an array by a constant or by
the same variable, what a pointer refers to, what an owner of ``OwnerTypes``
owns (``*``, ``->`` and its access functions), and a local reference or pointer
as what it is made of, unless that can have changed in between.

The second form is reported for a target of the kinds ``unique``, ``shared``,
``buffer`` and ``sharedbuffer`` of ``OwnerTypes`` and of the
`ValueHolderTypes`, when the source is a part of what it has: a member, an entry
of a buffer, what another unique owner or buffer there owns, or what a function
gives of it that is declared ``DMibReturnsPart()``: a member function, or any
function whose one parameter is declared so, of what that is given.

With a shared owner the assignment is right only while another owner keeps the
old object alive, which the body can't know. It is reported, unless the body
shows another owner: it was made as a copy, or copied, captured or given to a
function before. Taking the source to a local first is right either way.

What can't be told isn't reported:

- an entry of a container that both sides name, ``Values[i] =
  fg_Move(Values[i])``;
- two references or pointers that could be the same object, like parameters;
- what a function gives that declares nothing;
- a source behind a plain pointer or another shared owner in the old value;
- a class that holds an owner as a member and is assigned as a whole.

One wrong form is a known miss: code that sets the pointer to the target in what
is assigned, ``*pValue = fg_Move((pValue = &Value, Value))``. The pointer is set
before the assignment, so it can be of another object by then, and which one it
is set to isn't asked. An explicit ``(*pValue).operator = (...)`` names its
target first, and is silent there too.

A target written with a comma operator is reported like any other target: what
stands before the comma is not followed. That holds also where it makes the move
right, ``(pKept = pValue, pValue) = fg_Move(pValue->m_pNext)``. Write what
stands before the comma as its own statement. (With ``=`` it runs after the
source is named: where it changes what the source names, move the source to a
local first.)

Options
-------

.. option:: ValueHolderTypes

   The classes, beside those of ``OwnerTypes``, whose move assignment ends what
   the object had before it reads the source: that hold a value in themselves,
   an optional, a variant or a result, or entries, a linked list, as a
   semicolon-separated list. Empty by default; Malterlib's options file has its
   names. ``*`` and ``->`` of such a class are believed to give what it holds,
   unless it holds a reference, and so is a function that is declared
   ``DMibReturnsPart()``. A class that takes the source
   first, like the framework's JSON values and maps, doesn't belong here.

.. option:: SourceFirstTypes

   The owners of libraries whose move assignment takes the source before it ends
   the old value: only a move into itself is reported for them. An entry is
   believed: a wrong one silences the second form for that type. Default is
   ``std::unique_ptr;std::shared_ptr``.

Both are edited as every list of the checks
(:doc:`/clang-tidy/MalterlibOptionsFile`).
