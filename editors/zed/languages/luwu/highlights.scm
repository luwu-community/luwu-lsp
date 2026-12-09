; Keywords

[
  "local"
  "while"
  "repeat"
  "until"
  "for"
  "in"
  "if"
  "elseif"
  "else"
  "then"
  "do"
  "function"
  "end_keyword"
  "return"
  (continue_statement)
  (break_statement)
] @keyword

(type_alias_declaration
  [
    "export"
    "type"
  ] @keyword)

(type_function_declaration
  [
    "export"
    "type"
  ] @keyword)

(function_declaration
  "export" @keyword)

(local_variable_declaration
  "export" @keyword)

(const_variable_declaration
  "export" @keyword)

(declare_global_declaration
  "declare" @keyword)

(declare_global_function_declaration
  "declare" @keyword)

(declare_class_declaration
  [
    "declare"
    "class"
    "extends"
  ] @keyword)

(declare_extern_type_declaration
  [
    "declare"
    "extern"
    "type"
    "extends"
    "with"
  ] @keyword)

; Punctuations

[
    "("
    ")"
    "["
    "]"
    "{"
    "}"
    "<"
    ">"
] @punctuation.bracket

[
    ";"
    ":"
    ","
    "."
    "->"
] @punctuation.delimiter

; Operators

(binary_expression
  [
    "<"
    ">"
  ] @operator.comparison)

[
  "=="
  "~="
  "<="
  ">="
] @operator.comparison

[
  "not"
  "and"
  "or"
] @operator.logical

[
  "="
  "+="
  "-="
  "*="
  "/="
  "//="
  "%="
  "^="
  "..="
  "?="
] @operator.assignment

[
  "+"
  "-"
  "*"
  "/"
  "//"
  "%"
  "^"
] @operator.arithmetic

[
  "#"
  "&"
  "|"
  "::"
  ".."
  "?"
  "?."
  "?:"
  "?["
] @operator

; Luwu ok operators: the leave forms `x ? break` and `x ? continue`
(ok_leave
  [
    "break"
    "continue"
  ] @keyword)

; Variables

(identifier) @variable

(string_interpolation
  [
    "{"
    "}"
  ] @punctuation.special) @embedded

(type_binding
  (identifier) @variable.parameter)

((identifier) @variable.special
  (#any-of? @variable.special "math" "table" "coroutine" "bit32" "utf8" "os" "debug" "buffer"
    "vector"))

((identifier) @variable.special
  (#match? @variable.special "^_[A-Z]*$"))

; Tables

(table_constructor
  [
    "{"
    "}"
  ] @constructor)

(field_identifier) @property

; Constants

(nil) @constant.builtin

((identifier) @constant.builtin
  (#eq? @constant.builtin "_VERSION"))

(
  [
    (identifier)
    (field_identifier)
  ] @constant
  (#match? @constant "^[A-Z][A-Z][A-Z_0-9]*$"))

; Literals

(number) @number

[
  (true)
  (false)
] @boolean

(string) @string
(escape_sequence) @string.escape

(string_interpolation
  [
    "{"
    "}"
  ] @punctuation.special)

(interpolated_string
  [
    "`"
  ] @string)

(string_content) @string

; Types

(table_property_attribute) @attribute

(typeof_type
  "typeof" @function.builtin)

(type_identifier) @type

(type_reference
  prefix: (identifier) @variable.namespace)

(type_reference
  prefix: (identifier) @constant.namespace
  (#match? @constant.namespace "^[A-Z][A-Z][A-Z_0-9]*$"))

; Functions

(function_declaration
  name: [
    (identifier) @function
    (dot_index_expression
      field: (field_identifier) @function)
  ])

(method_index_expression
  method: (field_identifier) @function)

(local_function_declaration
  name: (identifier) @function)

(const_function_declaration
  [
    "const" @keyword
    name: (identifier) @function
  ])

(const_variable_declaration
  "const" @keyword)

(declare_global_function_declaration
  name: (identifier) @function)

(class_function
  name: (identifier) @function)

(parameters
  [
    (binding
      name: (identifier) @variable.parameter)
    (variadic_parameter "..." @variable.parameter)])

((identifier) @variable.special
  (#eq? @variable.special "self"))

(explicit_type_parameter_instantiation
  function: [
    (identifier) @function
    (dot_index_expression
      field: (field_identifier) @function)
  ])

(function_call
  name: [
    (identifier) @function
    (dot_index_expression
      field: (field_identifier) @function)
  ])

(parameter_attribute
   name: (identifier) @attribute)

(attribute
  [
    "@" @attribute
    name: (identifier) @attribute
  ])

; require(""), (require)("")
(function_call
  name: [
    (identifier) @function.builtin
    (parenthesized_expression
      (identifier) @function.builtin)
  ]
  (#any-of? @function.builtin
    "require" "assert" "error" "gcinfo" "getfenv" "getmetatable" "next"
    "newproxy" "print" "rawequal" "rawget" "select" "setfenv" "setmetatable"
    "tonumber" "tostring" "type" "typeof" "ipairs" "pairs" "pcall" "xpcall"
    "unpack"))

; tbl.__index, tbl:__index
(function_call
  name: [
    (dot_index_expression
      field: (field_identifier) @function.builtin)
    (method_index_expression
      method: (field_identifier) @function.builtin)
  ]
  (#any-of? @function.builtin
    "__index" "__newindex" "__call" "__concat" "__unm" "__add" "__sub" "__mul"
    "__div" "__idiv" "__mod" "__pow" "__tostring" "__metatable" "__eq" "__lt"
    "__le" "__mode" "__gc" "__len" "__iter" "__ok" "__radd" "__rsub" "__rmul"
    "__rdiv" "__ridiv" "__rmod" "__rpow" "__rconcat"))

(function_call
  name: (dot_index_expression
    table: (identifier) @variable.special
    field: (field_identifier) @function.builtin)
  (#any-of? @variable.special "math" "table" "string" "coroutine" "bit32" "utf8" "os" "debug"
    "buffer" "vector"))

; string.match
(function_call
  name: (dot_index_expression
    table: (identifier) @variable.special
    (#eq? @variable.special "string")
    field: (field_identifier) @function.builtin
    (#any-of? @function.builtin "find" "match" "gmatch" "gsub"))
  arguments: (arguments
    (string)
    (string
      content: (_) @string.regex) @string.regex))

; ("string"):match
(function_call
  name: (method_index_expression
    method: (field_identifier) @function.builtin
    (#any-of? @function.builtin "find" "match" "gmatch" "gsub"))
  arguments: (arguments
    (string
      content: (_) @string.regex) @string.regex))

; TODO: Special highlight for type methods and the `types` library in type functions when it's possible
; to query descendants.

; Comments

(comment) @comment

(hash_bang_line) @preproc

((comment) @comment.doc
  (#match? @comment.doc "^[-][-][-]"))

((comment) @comment.doc
  (#match? @comment.doc "^[-][-](%s?)@"))

; Luwu
;
; tree-sitter-luau doesn't know Luwu's syntax. Its keywords come out as identifiers (or as leaves of error
; nodes), so they're colored by their text. These are contextual keywords, so a variable named `match` or
; `class` gets the same color; a real Luwu grammar replaces this block.

((identifier) @keyword
  (#any-of? @keyword
    "class" "trait" "symbol" "public" "private" "final" "const" "export" "implements" "needs"
    "when" "give" "match" "case" "expect" "declare" "extern" "with" "is" "as" "try" "inherit"
    "static" "shared" "own" "scoped"))

((identifier) @variable.special
  (#eq? @variable.special "Self"))

((identifier) @constant.builtin
  (#eq? @constant.builtin "none"))

; Where the parser gave up on Luwu syntax (a class body, a comprehension), it lexes the reserved words that follow
; as identifiers too. No real identifier can have these names, so coloring them by text only affects error regions.

((identifier) @keyword
  (#any-of? @keyword
    "local" "function" "end" "return" "if" "then" "elseif" "else" "for" "in" "while" "do" "repeat" "until"
    "break" "continue"))

((identifier) @operator.logical
  (#any-of? @operator.logical "and" "or" "not"))

((identifier) @constant.builtin
  (#eq? @constant.builtin "nil"))

((identifier) @boolean
  (#any-of? @boolean "true" "false"))

; The grammar lexes these as keyword tokens, but the patterns above only color them inside the declarations
; it knows. In an error region they sit loose, so color the tokens wherever they are.

[
  "const"
  "export"
  "type"
  "declare"
  "class"
  "extends"
  "extern"
  "with"
] @keyword

; Luwu bundles: a position reads like a field, and the `.` of `.(` belongs to its bracket.

(position) @property

(bundle
  "." @punctuation.bracket)

(bundle_type
  "." @punctuation.bracket)

; Luwu type tests: `is`, `is not` and `implements` are keywords, and so is the type a test names (`x is string`). In
; `is Cat(name, age)` and `is Pod { x, y }` the class is a type and the names are bindings, never a call or a table.

(type_test
  [
    "is"
    "not"
    "implements"
  ] @keyword)

(pattern_binding
  [
    "is"
    "not"
    "implements"
  ] @keyword)

(pattern_field
  [
    "is"
    "not"
    "implements"
    "as"
  ] @keyword)

(pattern_rest
  ".." @operator)

(pattern_rest
  "as" @keyword)

(pattern_class
  (identifier) @type)

(pattern_class
  .
  (identifier) @keyword
  .
  (#any-of? @keyword
    "string" "number" "integer" "boolean" "buffer" "vector" "table" "function" "thread" "userdata" "object" "class" "trait"
    "bundle" "vec" "vecdeque" "orderedmap" "text"))

(pattern_binding
  name: (identifier) @variable)

(pattern_field
  name: (identifier) @variable)

(bundle_pattern
  "." @punctuation.bracket)
