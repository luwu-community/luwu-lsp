# Hovers

<!-- keyword: and -->
Boolean operator that evaluates truthy if the LHS and RHS are both true.
<!-- /keyword -->

<!-- keyword: break -->
Early exit from a `for`, `while`, or `repeat` loop.
<!-- /keyword -->

<!-- keyword: do -->
Used to separate the loop body from the looping condition or when used standalone, makes a `do ... end` block to scope local variables and expressions in a way that they don't leak to outside code.
<!-- /keyword -->

<!-- keyword: do_expr -->
A `do` expression runs its block and evaluates to the value its `give` gives.
<!-- /keyword -->

<!-- keyword: give -->
Exits the enclosing `do` expression with this value.
<!-- /keyword -->

<!-- keyword: push_operator -->
Pushes values onto the end of a container: `container <+ value`.

```luwu
const cats = {}
cats <+ "meow"
cats <+ "mrrp", "nya" -- pushes both
cats <+ get_cats() -- pushes every value get_cats returns
cats <+ maybe_cat -- pushes nothing if maybe_cat is nil
```

On a table, it works like `table.insert`. A value whose metatable has `__push` gets every non-nil value in one call instead.
Pushing to a `const` variable is fine: it changes the table, not the variable.
<!-- /keyword -->

<!-- keyword: pop_operator -->
Removes the last element of a container and evaluates to it: `<-container`. An empty table pops `nil`.

```luwu
const stack = { 1, 2, 3 }
const top = <-stack -- 3; stack is now { 1, 2 }

while local job = <-queue do
    run(job)
end
```

On a table, it works like `table.remove`. A value whose metatable has `__pop` returns what that returns instead.
<!-- /keyword -->

<!-- keyword: when -->
Separates the clauses of an `if` condition; the branch runs only when every clause passes.
<!-- /keyword -->

<!-- keyword: loop_when -->
Skips the elements of a `for` loop or table comprehension that fail its conditions. Each `when` adds a condition, and
`when const` binds a name for the body:

```luwu
for _, user in users
when const email = user.email
when email ~= ""
do
    send(email)
end
```
<!-- /keyword -->

<!-- keyword: while_when -->
Separates the clauses of a `while` condition. The loop runs its body again only when every clause passes:

```luwu
while
    const job = <-queue
    when job.ready
do
    run(job)
end
```
<!-- /keyword -->

<!-- keyword: match -->
A `match` expression tests a value against its arms in order and evaluates to the value of the first arm that matches.

```luwu
const label = match const n = count()
    case is 0 then "none"
    when n < 10 then "a few"
    else "many"
```

The last arm has to match every value: it's an `else`, or a `case` with a name and no `when`.
<!-- /keyword -->

<!-- keyword: match_stat -->
A `match` statement tests a value against its arms in order and runs the block of the first arm that matches.

```luwu
match const event = next_event()
    case is Click {x, y} then
        press(x, y)
    when event == nil then
        print("no events")
    else
        log(event)
end
```

With no `else`, a value that no arm matches runs nothing.
<!-- /keyword -->

<!-- keyword: case -->
Starts a `match` arm. `case is <pattern>` tests the value, and a name after `case` binds the value for the arm, so
`case n is number when n > 10` names the value `n`.
<!-- /keyword -->

<!-- keyword: match_when -->
Starts a `match` arm that tests conditions without a pattern, such as `when n > 10 then` in a `match` whose header names
the value `n`.
<!-- /keyword -->

<!-- keyword: match_then -->
Separates a `match` arm's pattern and conditions from its value or block.
<!-- /keyword -->

<!-- keyword: match_else -->
Starts a `match`'s last arm, which runs when no arm before it matched.
<!-- /keyword -->

<!-- keyword: is_pattern -->
`value is <pattern>` is true when the value matches the pattern, and narrows it in the branch the pattern guards.
A pattern can be a literal, `nil`, `none`, a type like `string`, a class, or a bundle, and `|` joins alternatives:

```luwu
if animal is Cat(name is string, age) then
    print(`{name} is {age}`)
end
if code is 200 | 204 then
    print("ok")
end
```

A class pattern's fields can nest patterns and bind names, which are in scope wherever the pattern holds.
<!-- /keyword -->

<!-- keyword: is_not_pattern -->
`value is not <pattern>` is true when the value matches none of the pattern's alternatives. Unlike `is`, `is not` can't
bind names, because a value that matched nothing has no fields to read them from:

```luwu
return nil if path is not string | FilePath
```
<!-- /keyword -->

<!-- keyword: implements_pattern -->
`value implements <traits>` is true when the value is an object whose class implements one of the traits, and narrows
it in the branch the pattern guards:

```luwu
if file implements Readable | Seekable then
    file:read()
end
```
<!-- /keyword -->

<!-- keyword: if -->
Branch on a conditional expression.
Most values are considered `truthy`, including all strings, numbers, complex types, etc.

In Luwu, `false`, `none`, and `nil` are considered falsy.

If statements:

```luwu
if x == y then
    do_something(x)
end
if (x == y) or z then
    const computed = compute_something(x, y)
    do_something(computed)
else
    do_something(y)
end
if x ~= y then
    do_something(x)
elseif type(x) == "number" and type(y) == "string" then
    do_something_else(x, y)
end
```

Luwu also supports `if` *expressions*:

```luwu
const thing_to_add =
    if x == y then
        do_something(compute_something(x, y))
    else
        do_something(y)
```

Unlike `if` statements, `if` expressions must contain only one expression in each of its branches, evaluate to at least one value, require an `else` branch, and do not terminate with `end`.
<!-- /keyword -->

<!-- keyword: if_expr -->
Choose between two expressions based on a condition; `if` *expressions* evaluate to a value rather than branching control flow.

```luwu
const name = if typeof(value) == "string" then value else tostring(value)

const level =
    if score > 100 then
        "Expert"
    elseif score > 50 then
        "Intermediate"
    else
        "Beginner"
```

Unlike `if` statements, `if` expressions contain exactly one expression per branch, evaluate to at least one value, require an `else` branch, and do not terminate with `end`.
<!-- /keyword -->

<!-- keyword: else -->
Add a final, catch-all branch to an `if` statement or expression.
<!-- /keyword -->

<!-- keyword: elseif -->
Add a separate conditional branch to an `if` statement or expression.

```luwu
if x ~= y then
    -- do something
elseif x == (y - 2) then
    -- do something else
end
const found_cat = if cat == nyla then nyla elseif cat == taz then cats[taz] else none
if cat then
    cat:meow()
end
```
<!-- /keyword -->

<!-- keyword: end -->
Used to terminate functions and blocks of code.
<!-- /keyword -->

<!-- keyword: false -->
A falsy boolean value that can be used in boolean logic. The other falsy values in Luwu are `none` and `nil`.
<!-- /keyword -->

<!-- keyword: for -->
Create loop statements to iterate over containers (or a set number of times).

```luwu
-- iterate over an array
const cats: { string } = { "Taz", "Nyla", "Nanuk", "Crazy", "Mr. Purrsalot" }
for index, cat in cats do
    print(cat)
end

-- iterate over a map
const animals: { [string]: Animal } = get_animals()
for animal_name, animal in animals do
    print(`name: {animal_name}`)
end

-- iterate 10 times
for i = 1, 10 do
    print(i)
end

-- iterate through an array backwards
for i = #cats, 1, -1 do
    print(i, cat)
end
```
<!-- /keyword -->

<!-- keyword: function -->
Defines a `function`. A function may be called to evaluate a code block and `return` a result.

Functions are first-class and can be passed around, passed to functions, used as a key in a hash table, and more.
In the type system, functions are represented with `(paramname: Type) -> (ReturnType1, ReturnType2)` syntax.

Named functions should be defined with the `const` or `local` keyword in front of them so they can be inlined by the compiler.

```luwu
-- Named function 'add'
const function add(x, y)
    return x + y
end
const added = add(1, 2)
-- the above code is syntax sugar for the unnamed function:
const add = function(x, y)
    return x + y
end
const added = add(1, 2)

local function read(path: string): string?
    local success, contents = pcall(fs.readfile(path))
    if success and contents then
        return contents
    end
    return nil
end

const f = function(name: string | number)
    if type(name) == "string" then
        print(`hi {name}`)
    elseif type(name) == "number" then
        print(`hi {names[name]})`
    end
end
const res = dothing(f)
```

Functions can be used as expressions:

```luwu
const cats = {
    {
        name = "Nyla",
        kittens = (function() -- an immediately invoked function expression (IIFE)
            local cats = 0
            local kittens = getkittensbyid("Nyla")
            return #kittens
        end)(),
    }
}
```

There is a special syntax for adding functions to tables:

```luwu
local module = {}
function module.functionName()
    -- do something
end
```

Functions can be hoisted to be called above their actual definitions.

```luwu
local extra_work: (string) -> { string }
const function do_something(thing: string)
    const result = extra_work(thing)
    return string.sub(result[1], 1, 8)
end

-- note the lack of const or local here, plain 'function' actually assigns to the `local` above.
function extra_work(thing: string): { string }
    return str.splitlines(thing)
end

const lines = "hi\nI use Luwu and Luau together\nIn the same codebase."
print(do_something(lines))
```

Calling a function can throw an error (also called an exception). To catch errors, use the builtin `pcall` or `xpcall` functions.
<!-- /keyword -->

<!-- keyword: in -->
<!-- /keyword -->

<!-- keyword: local -->
Define a new locally-scoped variable (binding).

Unlike `const` bindings, `local` bindings may be mutated by reassignment.

```luwu
local firstName = getFirstName()
if firstName then
    local lastName = getLastName(firstName)
end
-- lastName no longer exists here
```

You can use this with the `function` keyword to define a `local function`.

```luwu
local function foo(x: string, y: number)
    print(x, y)
end
-- this is syntax sugar (except in optimizations) to
local foo = function(x: string, y: number)
    print(x, y)
end
```
<!-- /keyword -->

<!-- keyword: nil -->
A falsy value that represents nonexistence. When set as the value of a table, erases that key from the table, possibly creating a hole in the table if the table is an array.

For an alternative that can be stored in tables, see `none`.

In the type system, `nil` can be represented by name or by the postfix operator `?`.
<!-- /keyword -->

<!-- keyword: not -->
<!-- /keyword -->

<!-- keyword: or -->
<!-- /keyword -->

<!-- keyword: repeat -->
Repeats a block `until` a condition has been reached. Local variables in the scope of the `repeat` block are visible in the `until` block.
<!-- /keyword -->

<!-- keyword: return -->
Used as a statement to exit a function and provide zero or more values back to the caller.

Most of the time, you should return one value. If you only want to return a value sometimes,
return `nil` instead of returning nothing.

```luwu
-- This function returns 0 values
const function do_something(thing: string | nil | none)
    if not thing then -- handles both `nil` and `none`
        return
    end
    handle_thing(thing)
end

-- a normal function returns only one value
const function do_thing(thing)
    if isbad(thing) then
        return nil
    end
    const calculated = calc(thing)
    if calculated then
        return calculated
    end
    local derived = 0
    for _, element in thing.elements do
        const der = derive(element)
        derived += dir
    end
    return derived
end
```

A function that returns multiple values is called a "multiret function"; these include the common standard library functions `string.match` and `pcall`.

If your function returns multiple values, you should return the same number of values on all codepaths.

```luwu
const function call()
    return "hi", "bye"
end
const hi, bye = call()

const name, age = string.match("Cat<([%w]+), ([%d]+)")
assert(name ~= nil and age ~= nil)
```
<!-- /keyword -->

<!-- keyword: then -->
Separates the condition in an `if` or `elseif` branch from the branch body.
<!-- /keyword -->

<!-- keyword: true -->
A truthy boolean value. Also used as a value in 'sets' to represent existence.
<!-- /keyword -->

<!-- keyword: until -->
Specifies the terminating conditional expression of a `repeat` loop.
The `until` expression may refer to locals from the `repeat` block.
<!-- /keyword -->

<!-- keyword: while -->
Creates a loop that keeps repeating while its condition holds `true`.

```luwu
while #elements > 0 do
    const popped = table.remove(elements, 1)
    dosomething(popped)
end

while true do
    -- spin forever (don't do this)
end
```
<!-- /keyword -->

<!-- keyword: class -->
Define a unique data structure with fields, functions, and methods.

```luwu
class Cat
    name: string
    age: number
    function speak(self, message: string?): string
        message = message or "meow"
        return `{self.name} says {message}`
    end
end
-- use the table constructor to create an `object` of this class
const cat = Cat { name = "Taz", age = 12 }
```

To import your class in another module (another file), `export` it with `export class`.

A class can have a *primary constructor* with a *field parameter list*.
This allows passing fields positionally instead of through the table constructor.

```luwu
export class Name(first: string, last: string, middle: string?)
    function middle_initial(self): string?
        if self.middle then
            return string.sub(self.middle(1, 1))
        end
        return nil
    end
    function to_email_address(domain = "gmail.com"): string
        const first = string.lower(string.sub(self.first, 1, 3))
        const last = string.lower(self.last)

        return `{last}-{first}@{domain}`
    end
    function parse(s: string): Name | Error
        -- ...
    end
end
export class User private (
    public name: Name,
    private date_of_birth: DateTime,
    private ssn: string
)
    public const userid = make_user_id()
    public email = name:to_email_address()

    public function new(name: string | Name): User?
        -- ...
    end
end
```

Use `class.isinstance` to check if an `object` is an instance of a class.

```luwu
type Animal =
    | Cat
    | Dog
const function get_animal(name): Animal | none
    const animal: Animal? = get_animal_by_name(name)
    if not animal then
        return none
    end
    return animal
end

const animal = get_animal("Taz")
if animal then
    if class.isinstance(animal, Cat) then
        print(animal:meow())
    elseif class.isinstance(animal, Dog) then
        print(animal:bark())
    end
end
```

More complicated classes can have the `public`, `private`, `const` keywords, generic parameters, and default values.

```luwu
export class Set<T> private () -- hide default constructor
    private const inner: { [T]: true? } = {}
    public function new<T>(): Set<T>
        return Set() :: Set<T>
    end
    public function set(self, v: T)
        self.inner[v] = true
    end
    public function has(self, v: T): boolean
        return self.inner[v] ~= nil
    end
    public function unset(self, v: T)
        if self.inner[v] then
            self.inner[v] = nil
        end
    end
end

const setty = Set.new<<string>>()
setty:set("Taz")
assert(setty:has("Taz"), "sets are broken")
setty:unset("Taz")
assert(setty:has("Taz") == false, "sets are broken 2")
```
<!-- /keyword -->

<!-- keyword: continue -->
Skip to the next iteration of a loop.
<!-- /keyword -->

<!-- keyword: const -->
Defines an immutable `local` binding. It is a syntax error to try to change the value of this binding.

```luwu
const x = 2
x += 1 -- syntax error

const function foo()
    do_something()
end
```
<!-- /keyword -->

<!-- keyword: public -->
An access specifier that marks a class field (property) or function (normal function or method) as accessible from outside the lexical scope of that class. This keyword can be omitted if every member of the class is `public`.

```luwu
class Cat
    name: string -- implicitly public
    function meow(self) -- implicitly public
    end
end

class List<T>
    private inner: { T }
    -- class contains a private field, public fields/functions must be marked explicitly
    public allocated_capacity: number = 42
    public function __init(self, ...: T)
    end
    public function with_capacity(cap: number)
    end
end
```
<!-- /keyword -->

<!-- keyword: private -->
An access specifier that forbids a class field, function, or method from being accessible outside the lexical scope of the class.

Attempting to access a `private` member from outside its class raises a runtime error.

```luwu
class RsaKeys
    public public_key: string
    private private_key: string
    public function __init(self, pub, priv)
        self.public_key = pub
        self.private_key = priv
    end
end
const key = RsaKeys(publickey(), privatekey())
print(key.public_key) -- all good
print(key.private_key) -- runtime error
```
<!-- /keyword -->

<!-- keyword: export -->
Exposes a type or value to other modules (other files) to be `require`-d.
<!-- /keyword -->

<!-- keyword: type -->
Creates a type alias, usually for a table or function type:

```luwu
type Cat = {
    what: "Cat",
    name: string,
    age: number
}
const cat: Cat = { -- throws type error if missing any fields
    what = "Cat",
    name = "Taz",
    age = 12,
}
```
<!-- /keyword -->

<!-- keyword: typeof -->
<!-- /keyword -->

<!-- keyword: read -->
Makes a field of a table type readonly. Code can read the field but can't assign to it.

```luwu
type Point = { read x: number, read y: number }
const tags: { read string } = { "cat", "dog" }
```

On an indexer (`{ read string }` or `{ read [string]: number }`) every entry is readonly.
<!-- /keyword -->

<!-- keyword: write -->
Makes a field of a table type write-only. Code can assign to the field but can't read it.

```luwu
type Sink = { write value: number }
```

A field written without `read` or `write` can be both read and assigned.
<!-- /keyword -->

<!-- keyword: self -->
<!-- /keyword -->

<!-- keyword: __init -->
<!-- /keyword -->

<!-- keyword: export_class -->
Make a class available to other modules.

```luwu
-- list.luwu
export class List<T>
    private inner: { T }
    -- class contains a private field, public fields/functions must be marked explicitly
    public allocated_capacity: number = 42
    public function __init(self, ...: T)
    end
    public function with_capacity(cap: number)
    end
end
-- useslist.luwu
-- due to current lack of an equivalent import keyword, you need to do this
const list = require("./list")
const List = list.List
type List<T> = list.List

const listy = List("Taz", "Nanuk", "Nyla")
```

<!-- /keyword -->

<!-- keyword: export_type -->
Create and export a type alias, usually for a table or function type:

```luwu
-- cats.luwu
export type Cat = {
    what: "Cat",
    name: string,
    age: number
}
const cat: Cat = { -- throws type error if missing any fields
    what = "Cat",
    name = "Taz",
    age = 12,
}
-- other.luwu
const cats = require("./cats")
type Cat = cats.Cat
const cat2: Cat = {
    what = "Cat",
    name = "Nanuk",
    -- Type error: missing required field 'age'...
}
```
<!-- /keyword -->

<!-- keyword: const_function -->
A `local function` binding that cannot be mutated. Like `local function`s, these may be inlined by the compiler if their function bodies are small enough.
<!-- /keyword -->

<!-- keyword: class_const -->
A modifier that marks a `const` field of a class. A `const` field may only be mutated during construction (during `__init`) and cannot be reassigned afterwards.

```luwu
local last_id = 1
class Id
    -- implicitly public
    const inner: number
    function __init(self)
        self.inner = 1231321321321
        const last = last_id
        last_id += 1
        self.inner = last -- can still be mutated
    end
end
self.inner = 2 -- runtime error
```
<!-- /keyword -->

<!-- keyword: primary_constructor_private -->
In this position, the `private` keyword marks the class's **primary constructor** (class field parameter constructor) as private.

To instantiate this class from outside its scope, you need to call a `public` function (often called a factory function) that returns an object of this class.

```luwu
class PositiveNumber private (
    const inner: number -- this field is public by default even though constructor is private
)
    function new(n: number): PositiveNumber?
        if n >= 0 then
            return PositiveNumber(n) -- fine, we're inside the class
        end
        return nil
    end
end

const positive = PositiveNumber.new(42)
const bad = PositiveNumber(-1) -- runtime error: the primary constructor is private
```

Marking only the primary constructor `private` does *not* force you to give an explicit access specifier to every other field and function of the class; those stay implicitly `public`.
<!-- /keyword -->

<!-- keyword: primary_constructor_public -->
In this position, `public` explicitly marks the class's primary constructor as `public`.

Since this is already the default, you'll typically see it here for emphasis/clarity when a class has private members.

```luwu
class Seal public (name: string)
    private id = next_id()
    public blubber = 100
end
```
<!-- /keyword -->

<!-- keyword: primary_constructor_param_public -->
An access specifier that marks this field introduced by the class's primary constructor (field parameter list) as `public`. This keyword may be omitted when the class has 0 `private` members.

```luwu
class Particle private (
    public position: Vector2,
    public velocity: Vector2,
    private mass: number
)
    public function spawn(position: Vector2): Particle
        return Particle(position, Vector2.zero, 1)
    end
end

const p = Particle.spawn(Vector2.zero)
print(p.position) -- all good
print(p.mass) -- runtime error, mass is private
```

A `const` modifier goes after the access specifier: `public const position: Vector2`.
<!-- /keyword -->

<!-- keyword: primary_constructor_param_private -->
An access specifier that marks this field introduced by the class's primary constructor (field parameter list) as `private`. Attempting to access a private field outside the lexical scope of its class raises a runtime error.

```luwu
class SshKey private (
    public const public_key: string,
    private const private_key: string
)
    public function keygen(): SshKey
        const keys = crypt.ssh.keygen()
        return SshKey(keys.public, keys.private)
    end
end
```

If *any* parameter carries an access specifier, every other parameter and every class member must carry one too.
<!-- /keyword -->

<!-- keyword: primary_constructor_param_const -->
Marks this field introduced by the class's primary constructor (field parameter list) as `const`. A `const` field may only be set during object construction; attempting to reassign it later raises a runtime error.

The `const` modifier goes after the access specifier (`public` or `private`) when an access specifier is present.

```luwu
class Circle(
    public const radius: number,
    private const id = next_id()
)
    public function grow(self, by: number): Circle
        -- self.radius += by would be a runtime error, so build a new one
        return Circle(self.radius + by)
    end
end
```
<!-- /keyword -->

<!-- keyword: directive_strict -->
Enable **strict** typechecking mode for this file. Strict mode helps you catch errors before your program runs into them at runtime.

This is the default in Luwu; use `--!nonstrict` to revert to the Luau default.
<!-- /keyword -->

<!-- keyword: directive_nonstrict -->
Use **nonstrict** typechecking mode in this file. Nonstrict mode issues type errors for calls to `@checked` embedder-defined functions,
unknown globals (mistyped identifiers), unknown types and generics, and parameters used incorrectly that *will* result in runtime errors.

It is purposely very relaxed and is primarily focused on improving the quality of inferring untyped code.
<!-- /keyword -->

<!-- keyword: directive_nocheck -->
Skip type checking for this file. You may need this if you're dealing with Lua code or extreme legacy code that throws TypeErrors in **nonstrict** mode.
<!-- /keyword -->

<!-- keyword: directive_nolint -->
Disable specific lints for this file, or use with zero arguments to disable all lints.

```luwu
--!nolint LocalUnused
--!nolint LocalShadow
```

Available lints: `UnknownGlobal`, `DeprecatedGlobal`, `GlobalUsedAsLocal`, `LocalShadow`, `SameLineStatement`, `MultiLineStatement`, `LocalUnused`, `FunctionUnused`, `ImportUnused`, `BuiltinGlobalWrite`, `PlaceholderRead`, `UnreachableCode`, `UnknownType`, `ForRange`, `UnbalancedAssignment`, `ImplicitReturn`, `DuplicateLocal`, `FormatString`, `TableLiteral`, `UninitializedLocal`, `DuplicateFunction`, `DeprecatedApi`, `TableOperations`, `DuplicateCondition`, `MisleadingAndOr`, `CommentDirective`, `IntegerParsing`, `ComparisonPrecedence`, `RedundantNativeAttribute`
<!-- /keyword -->

<!-- keyword: directive_optimize -->
Set the optimization level the compiler uses for this file. Levels are `0`, `1` and `2`.

```luwu
--!optimize 2
```

The default optimization level is usually 1, but is often set to 2 by embedders in production environments.

- `0` — no optimization; the bytecode follows the source extremely closely.
- `1` — the default. Optimizes without making the program harder to debug: builtin calls, constant folding.
- `2` — adds optimizations that harm debuggability, most importantly **function and method inlining** and loop unrolling.

```luwu
-- local and const functions can be inlined
const function foo(x: number, y: number)
    return (x * y * 100) // 2
end

const nums = foo(12, 15) -- this call will always be inlined in O2

class Rectangle(width: number, height: number)
    function area(self)
        return self.width * self.height
    end
end

const rect = Rectangle(12, 14)
const area = rect:area() -- this method is inlined because `rect` comes directly from a class constructor

class Item(
    public name: string,
    public category: string,
    public price: number
)
    private const id = next_id()

    public function is_expensive(self)
        return self.price >= 100
    end
    private function needs_purchase_auth(self)
        return self:is_expensive() 
            or self.category == "Computing"
            or self.category == "Drinks"
    end
    public function purchased(self, user: User)
        assert(class.isinstance(user, User), "Passed user should be a user")
        -- needs_purchase_auth and is_expensive should be inlined.
        if self:needs_purchase_auth() then 
            -- prompt_purchase_auth may be inlined thanks to the assert call
            user:prompt_purchase_auth(self)
        end
    end
end

const item = Item("Laptop", "Computing", 1200)
-- purchased calls a private method `needs_purchase_auth` so it is not inlined here
item:purchased(user)
```
<!-- /keyword -->

<!-- keyword: directive_native -->
Compile this module to native code. Many embedders enable this by default. If your file is extremely large, you may
want to put `@native` attributes on each function you want native compilation for instead of enabling it for the entire file itself.

```luwu
--!native
```

Also raises the type information level, since native code generation uses type annotations to decide what to emit.
<!-- /keyword -->

<!-- keyword: directive_trust -->
Should the compiler trust type annotations to inline your code? Requires `--optimize 2` to also be enabled.

This significantly benefits:

- Object-oriented code with classes.
- String metamethods.

When enabled, significantly increases the speed of class-oriented code by allowing greedy inlining of methods based
on type annotations. When this is enabled, the runtime will check some type annotations, and throw a runtime error
when a value is not the expected type.
<!-- /keyword -->

<!-- keyword: attribute_deprecated -->

Marks this API as old, subject to removal, or no longer-recommended in new code.
Use `@deprecated` to tell users to should stop relying on this function, method, property, alias, field, etc., and what they should use instead.

It has two forms:

- a plain attribute: `@deprecated`
- a form that takes table parameters: `@[deprecated { reason = " some reason", use = "someotherapi"}]`

```luwu
@deprecated
function fs.readfile(path: string): string end

@[deprecated { use = "readfile", reason = "read doesn't say what it reads" }]
local function read(path: string): string
    return readfile(path)
end
```

Can be written on functions, variables, types, table fields, classes, class fields and parameters.
<!-- /keyword -->

<!-- keyword: attribute_native -->
Compiles this function to native code when native code generation is available, without making the whole file `--!native`.

Note this *disables* NCG for every other function in the module. The embedder may be enabling `--!native` on all chunks, so be
very careful when you use this if you want high performance.

```luwu
@native
local function length(x: number, y: number): number
    return math.sqrt(x * x + y * y)
end
```
<!-- /keyword -->

<!-- keyword: attribute_checked -->
Arguments passed to calls to this function get typechecked, even in nonstrict mode. Useless outside embedder definition files.
<!-- /keyword -->

<!-- keyword: attribute_noinline -->
Prevent a function or method from being inlined in `--!optimize 2` (O2) mode.
In highly optimized code, you might need this to keep cold paths away from hot paths (and prevent their inlining).

This can also be useful for making sure stack traces are fully accurate for a function; inlining can erase a function's original
call location, which might be important in debugging.

```luwu
@noinline
local function expensive(x: number): number
    return x * 2
end
```

Can be written on a local function, a const function, a class method or a function expression.
<!-- /keyword -->

<!-- keyword: declare_extern_type -->

An extern type is a userdata type the host provides, often implemented in a language like C++ or Rust.
Extern types are similar to classes, but every field/method on them is public and they are not allowed to have static (non-self) functions.

You will most likely find `declare extern type` syntax in host definition files to document the userdata types the host provides, but in Luwu you might
see them in regular user-code as well.

Extern types defined in an embedder-provided definitions file (often suffixed `.d.luwu` or `.d.luau`) are visible to the entire project (added to global types scope),
whereas extern types defined within a regular module are visible only to the current module (unless exported).
Declaring an `extern type` puts its type in the type system language's scope only.

Exported extern types defined in user code may be imported just like type aliases.

```luwu
-- websocket.luwu
export declare extern type Websocket
    read url: string
    function send(self, message: string)
    function close(self)
end

return {} :: { connect: (url: string) -> Websocket }
-- other.luwu
const websocket = require("./websocket")
type Websocket = websocket.Websocket
```

Extern type declaration headers may terminate with `with` for backwards compatibility with Luau: `declare extern type Cat with props: value end`
<!-- /keyword -->

<!-- keyword: trait -->
Define reusable functionality shared between classes.
Traits serve the purpose of interfaces and implementation inheritance in Luwu.

```luwu
trait Named
    expect name: Name
end
trait Aged(age = 0)
    final function is_adult(self)
        return self.age >= 18
    end
end
class Name(first: string, last: string, middle: string?)
    function parse(s: string): Name ... end
end
class Person(
    name: Name | string,
    age = 0
) implements Named, Aged(age)
    name: Name = if class.isinstance(name, Name) then name else Name.parse(name)
end
```

Traits are very similar to classes. In fact, there are only a few differences between traits and classes:

- Traits can `expect` classes to implement their members and do not need to define them in the trait body.
- Traits cannot define a real `function __init` (but can define `__create`).
- Traits cannot be directly constructed (only classes that implement them can)
- Trait members can be `final`.

Use `class.implements` to narrow upon a trait:

```luwu
trait Person
    expect name: string
end
trait Employee needs Person
    expect private pay: Salary | Money
end
trait Instructor needs Employee
    classes_taught: { Class } = {}
    average_rating: Rating? = nil
end

class Student(name) implements Person
    public name: string
    private gpa: number = 3
end
class Professor(name) implements Instructor
    public name: string
    private pay = Salary(50_000)
end
class TeachingAssistant(name) implements Instructor
    public name: string
    private pay = Money(20)
end
```

A trait can take parameters, passed by each implementing class: `class Coin(amount: number) implements Item("Currency", amount)`.

A trait that defines `__create` is a factory: calling the trait calls `__create`, which usually returns an object of one of the classes implementing it.

```luwu
trait Path
    expect raw: string
    function __create(raw: string)
        if string.sub(raw, 1, 1) == "@" then
            return RequirePath(raw)
        end
        return RelativePath(raw)
    end
end

const main = Path("./src/main.luwu") -- a RelativePath
```
<!-- /keyword -->

<!-- keyword: export_trait -->
Make a trait available to other modules.
<!-- /keyword -->

<!-- keyword: implements -->
Traits this class implements. To check if an object of a class implements a trait, use `class.implements(obj, Trait)`.
<!-- /keyword -->

<!-- keyword: needs -->
List other traits this trait needs; classes must implement all traits listed here.
Traits that need other traits may access fields/functions on the traits they need.

A needed trait without parameters is implemented automatically.

Traits may override fields and functions of traits they need (as long as those members aren't `final`).

```luwu
trait Weapon needs Tool -- Tool and traits Tool needs are implemented automatically
    expect damage: number
end
```
<!-- /keyword -->

<!-- keyword: expect -->
Marks a member of a trait that every implementing class must declare itself.

```luwu
trait Tool
    expect private model: Model
    expect public function equipped?(self) -- `?`: classes may leave this one out
    expect function __init(self, props: Props) -- a constructor taking these arguments
end
```
<!-- /keyword -->

<!-- keyword: static -->
The `static` modifier is equivalent to `inherit(own & classes)`. Use it when you want a value to live on the class value itself; useful for
constants, default objects of your class, and using your class as a namespace. Use `own` if it doesn't matter if the value lives on a `class` or a
`trait`.

```luwu
class Button(public label: string)
    public static count = 0
    public static empty = Button("")
end

print(Button.count, Button.empty.label)
```
<!-- /keyword -->
<!-- keyword: shared -->
The `shared` modifier is equivalent to `inherit(own & classes & objects)`. Use it when you want one value on the class that its objects read too,
like a setting every object of the class uses. Methods (`function f(self)`) are `shared` without the modifier.

```luwu
class Cat(public name: string)
    public shared species = "Felis catus"
end

print(Cat.species, Cat("Mittens").species) -- the same value
```

Objects can't assign a `shared` field. Assign it through the class: `Cat.species = "..."`.
<!-- /keyword -->
<!-- keyword: own -->
The `own` modifier is equivalent to `inherit(own)`. Use it when a value should live only on the class or trait that declares it: the classes
implementing a trait don't get the trait's `own` members, and neither do their objects. In a class, `own` means the same as `static`.

```luwu
trait Theme
    own registry = {}
end

print(Theme.registry)
```
<!-- /keyword -->
<!-- keyword: scoped -->
Makes a trait's member trait-qualified. Code reads it as `obj:Trait.name` or `Class:Trait.name`, so it never clashes with a member of the class
or of another trait.

```luwu
trait Format
    expect scoped tag: string
end
class Hamster implements Format
    Format.tag = "pet"
end

print(Hamster:Format.tag) -- pet
```
<!-- /keyword -->
<!-- keyword: inherit -->
Lists the values that read a member, joined with `&`:

- `own`: the class or trait value that declares the member.
- `classes`: the class values of the classes that implement the trait.
- `objects`: the objects of those classes, or in a class, the class's objects.
- `traits`: every trait that needs the declaring trait.

```luwu
trait Pokeable
    inherit(traits) function poke(Self): string
        return `poked {class.name(Self)}`
    end
    inherit(own & traits) sounds = {}
end
```

`static`, `shared` and `own` are the same as `inherit(own & classes)`, `inherit(own & classes & objects)` and `inherit(own)`.
<!-- /keyword -->
<!-- keyword: inherit_own -->
The class or trait value that declares the member reads it. In a class, `own` and `classes` both mean the class value.
<!-- /keyword -->
<!-- keyword: inherit_classes -->
The class values of the classes that implement the trait read the member. In a class, `classes` means the class value.
<!-- /keyword -->
<!-- keyword: inherit_objects -->
Objects read the member: the objects of every implementing class, or in a class, the class's objects. A field with `objects` alone gives each object
a copy of its default.
<!-- /keyword -->
<!-- keyword: inherit_traits -->
Every trait that needs the declaring trait, directly or through other traits, gets a copy of the member. On the needing trait the member is `own`,
so write `inherit(classes & traits)` to give it to the classes too. Only a trait can use `traits`.
<!-- /keyword -->
<!-- keyword: final -->
Marks a field or function of a trait that implementing classes cannot override.

```luwu
trait Listener
    public final function on_event(self, event: Event)
        -- ...
    end
end
```
<!-- /keyword -->

<!-- !stop parsing -->
<!-- The keywords below only ever appear in embedder declaration/definition files which aren't supported yet in hovers -->

<!-- keyword: declare -->
<!-- /keyword -->

<!-- keyword: extends -->
<!-- /keyword -->
