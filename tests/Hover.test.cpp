#include "doctest.h"
#include "Fixture.h"
#include "LSP/DocumentationParser.hpp"
#include "LSP/Hovers.hpp"
#include "Flags.hpp"

LUAU_FASTFLAG(LuwuClasses)
LUAU_FASTFLAG(DebugLuwuMatchExpressions)
LUAU_FASTFLAG(LuwuDestructuring)
LUAU_FASTFLAG(LuwuGenericNominals)
LUAU_FASTFLAG(LuwuTraits)
LUAU_FASTFLAG(LuwuTableFunctionFields)
LUAU_FASTFLAG(DebugLuwuUserDefinedRefinements)
LUAU_FASTFLAG(LuauAllowGlobalDeclarationToBeCalledClass)
LUAU_FASTFLAG(DebugLuwuBuiltinClasses)
LUAU_FASTFLAG(DebugLuwuTryExpressions)
LUAU_FASTFLAG(LuwuNonePrimitive)
LUAU_FASTFLAG(LuwuDeclareStatements)

TEST_SUITE_BEGIN("Hover");

/// A hover puts a blank line before the rule separating the type from its documentation, so that the
/// code block above it and the prose below it don't read as one run-on block.
static const std::string kHoverDocumentationBreaker = "\n" + kDocumentationBreaker;

/// A hover reads: the type, then optionally a line saying where that type came from, then a rule and
/// the documentation. A test about the documentation pins the two ends and the provenance it cares
/// about, and leaves the exact markdown in between alone.
static void checkDocumentedHover(const std::string& hover, const std::string& code, const std::string& provenance, const std::string& documentation)
{
    bool startsWithType = hover.rfind(codeBlock("luwu", code), 0) == 0;
    CHECK_MESSAGE(startsWithType, "hover does not start with the type:\n" << hover);

    if (!provenance.empty())
    {
        bool saysWhereItCameFrom = hover.find(provenance) != std::string::npos;
        CHECK_MESSAGE(saysWhereItCameFrom, "hover does not say where the type came from:\n" << hover);
    }

    auto ending = kHoverDocumentationBreaker + documentation;
    bool endsWithDocumentation = hover.size() >= ending.size() && hover.compare(hover.size() - ending.size(), ending.size(), ending) == 0;
    CHECK_MESSAGE(endsWithDocumentation, "hover does not end with the documentation:\n" << hover);
}

/// A hover over a type written in terms of other types: the summary and its documentation come
/// first, and the types it referred to are expanded in a references section below.
static void checkReferencingHover(
    const std::string& hover, const std::string& code, const std::string& documentation, const std::vector<std::string>& referencedTypes)
{
    bool startsWithTypeAndDocumentation = hover.rfind(codeBlock("luwu", code) + kHoverDocumentationBreaker + documentation, 0) == 0;
    CHECK_MESSAGE(startsWithTypeAndDocumentation, "hover does not start with the type and its documentation:\n" << hover);

    bool hasReferences = hover.find("*References*") != std::string::npos;
    CHECK_MESSAGE(hasReferences, "hover has no references section:\n" << hover);

    for (const auto& referencedType : referencedTypes)
    {
        bool expandsReferencedType = hover.find(referencedType) != std::string::npos;
        CHECK_MESSAGE(expandsReferencedType, "hover does not expand " << referencedType << ":\n" << hover);
    }
}

/// The `DocumentedClass` in the test definitions file, as a hover links to it
static const std::string kDocumentedClassLink = "[`DocumentedClass`](file:///./tests/testdata/standard_definitions.d.luau#L120) *from* "
                                                "[@roblox global definitions](file:///./tests/testdata/standard_definitions.d.luau)";



TEST_CASE_FIXTURE(Fixture, "show_string_length_on_hover")
{
    auto source = R"(
        local x = "this is a string"
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "string (16 bytes)"));
}

/// Luau compatibility mode (`--luau-compat`) for the duration of a test. Restores every flag it touched.
struct ScopedLuauCompatibilityMode
{
    std::vector<std::pair<Luau::FValue<bool>*, bool>> saved;

    ScopedLuauCompatibilityMode()
    {
        for (Luau::FValue<bool>* flag = Luau::FValue<bool>::list; flag; flag = flag->next)
            saved.emplace_back(flag, flag->value);
        applyLuwuFlags(/* luauCompatibilityMode: */ true);
    }

    ~ScopedLuauCompatibilityMode()
    {
        applyLuwuFlags(/* luauCompatibilityMode: */ false);
        for (auto [flag, value] : saved)
            flag->value = value;
    }
};

TEST_CASE_FIXTURE(Fixture, "hover_code_blocks_are_luau_only_for_luau_files_in_compatibility_mode")
{
    ScopedLuauCompatibilityMode compat;

    auto source = R"(
        local x = "this is a string"
    )";

    lsp::HoverParams params;
    params.position = lsp::Position{1, 18};

    params.textDocument = lsp::TextDocumentIdentifier{newDocument("foo.luau", source)};
    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luau", "string (16 bytes)"));

    // Compatibility mode is for Luau code; a .luwu file is always Luwu
    params.textDocument = lsp::TextDocumentIdentifier{newDocument("bar.luwu", source)};
    result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "string (16 bytes)"));
}

TEST_CASE_FIXTURE(Fixture, "show_string_utf8_characters_on_hover")
{
    auto source = R"(
        local x = "this is an emoji: 😁"
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "string (22 bytes, 19 characters)"));
}

TEST_CASE_FIXTURE(Fixture, "named_function_in_a_table_literal_hovers_as_the_function")
{
    ScopedFastFlag luwuTableFunctionFields{FFlag::LuwuTableFunctionFields, true};

    // `function twice(...)` here means `twice = function(...)`, and the key `twice` lies inside the function's span
    auto source = R"(
        local t = {
            function twice(n: number): number
                return n * 2
            end,
        }
    )";

    auto uri = newDocument("foo.luwu", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{2, 23};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_MESSAGE(result->contents.value.find("string") == std::string::npos, result->contents.value);
    CHECK_MESSAGE(result->contents.value.find("number") != std::string::npos, result->contents.value);
}

TEST_CASE_FIXTURE(Fixture, "type_test_keyword_does_not_hover_as_the_class_library")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag matchExpressions{FFlag::DebugLuwuMatchExpressions, true};
    ENABLE_NEW_SOLVER();

    auto uri = newDocument("main.luwu", "class Point(public x: number) end\n"
                                        "local p: unknown = Point(1)\n"
                                        "local a = p is Point\n");

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};

    // `is`, which is between the operands of the `class.isinstance(p, Point)` it's parsed as
    params.position = lsp::Position{2, 13};
    CHECK_FALSE(workspace.hover(params, nullptr));

    // `Point` is still hovered as the class
    params.position = lsp::Position{2, 16};
    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_MESSAGE(result->contents.value.find("class Point") != std::string::npos, result->contents.value);
}

TEST_CASE_FIXTURE(Fixture, "pattern_values_and_bindings_in_a_condition_hover_with_their_types")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuDestructuring{FFlag::LuwuDestructuring, true};
    ScopedFastFlag matchExpressions{FFlag::DebugLuwuMatchExpressions, true};
    ENABLE_NEW_SOLVER();

    auto uri = newDocument("main.luwu", "class Point(public x: number) end\n"
                                        "local p: unknown = Point(1)\n"
                                        "if p is Point(px) then\n"
                                        "    print(px)\n"
                                        "end\n"
                                        "if p is Point {x as py} then\n"
                                        "    print(py)\n"
                                        "end\n"
                                        "if p is Point then\n"
                                        "    print(p)\n"
                                        "end\n"
                                        "if p is not Point then\n"
                                        "end\n");

    auto hoverAt = [&](size_t line, size_t column) -> std::string
    {
        lsp::HoverParams params;
        params.textDocument = lsp::TextDocumentIdentifier{uri};
        params.position = lsp::Position{line, column};
        auto result = workspace.hover(params, nullptr);
        return result ? result->contents.value : "";
    };

    // The tested value, before and after a pattern
    for (size_t line : {2, 5, 8})
    {
        std::string tested = hoverAt(line, 3);
        CHECK_MESSAGE(tested.find("local p: unknown") != std::string::npos, line << ": " << tested);
    }

    // Each binding, where the pattern declares it
    std::string px = hoverAt(2, 14);
    CHECK_MESSAGE(px.find("px: number") != std::string::npos, px);
    std::string py = hoverAt(5, 20);
    CHECK_MESSAGE(py.find("py: number") != std::string::npos, py);

    // A pattern's braces have no hover
    CHECK_EQ(hoverAt(5, 14), "");

    // The keyword shows the pattern's docs, not the `class` library
    std::string keyword = hoverAt(2, 6);
    CHECK_MESSAGE(keyword.find("matches the pattern") != std::string::npos, keyword);

    // `is not` is one keyword with separate docs, from either word
    for (size_t column : {6, 9})
    {
        std::string negated = hoverAt(11, column);
        CHECK_MESSAGE(negated.find("matches none") != std::string::npos, column << ": " << negated);
    }
}

TEST_CASE_FIXTURE(Fixture, "read_and_write_in_table_types_hover_as_keywords")
{
    ENABLE_NEW_SOLVER();

    auto uri = newDocument("main.luwu", "type Markup = { name: string }\n"
                                        "type A = { read Markup }\n"
                                        "type B = { read [string]: number }\n"
                                        "type C = { write name: string, read age: number }\n");

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};

    auto hoverAt = [&](unsigned int line, unsigned int character)
    {
        params.position = lsp::Position{line, character};
        auto result = workspace.hover(params, nullptr);
        return result ? result->contents.value : std::string("<no hover>");
    };

    CHECK_EQ(hoverAt(1, 12), getKeywordHoverDocs("read").value_or("<no docs>"));
    CHECK_EQ(hoverAt(2, 12), getKeywordHoverDocs("read").value_or("<no docs>"));
    CHECK_EQ(hoverAt(3, 12), getKeywordHoverDocs("write").value_or("<no docs>"));
    CHECK_EQ(hoverAt(3, 33), getKeywordHoverDocs("read").value_or("<no docs>"));
}

TEST_CASE_FIXTURE(Fixture, "loop_when_hovers_as_a_loop_condition")
{
    ENABLE_NEW_SOLVER();

    auto uri = newDocument("main.luwu", "local t = { 1 }\n"
                                        "for _, x in t when x > 0 do\n"
                                        "end\n"
                                        "for i = 1, 3\n"
                                        "when const y = t[i]\n"
                                        "when y > 0\n"
                                        "do\n"
                                        "end\n"
                                        "while\n"
                                        "    const z = t[1]\n"
                                        "    when z > 0\n"
                                        "do\n"
                                        "end\n"
                                        "if const w = t[1] when w > 0 then\n"
                                        "end\n"
                                        "const odd = { for _, x in t when x % 2 == 1 give x }\n");

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};

    auto hoverAt = [&](unsigned int line, unsigned int character)
    {
        params.position = lsp::Position{line, character};
        auto result = workspace.hover(params, nullptr);
        return result ? result->contents.value : std::string("<no hover>");
    };

    std::string loopWhen = getKeywordHoverDocs("loop_when").value_or("<no docs>");
    CHECK_EQ(hoverAt(1, 15), loopWhen);
    CHECK_EQ(hoverAt(4, 1), loopWhen);
    CHECK_EQ(hoverAt(5, 1), loopWhen);
    CHECK_EQ(hoverAt(15, 29), loopWhen);
    CHECK_EQ(hoverAt(10, 5), getKeywordHoverDocs("while_when").value_or("<no docs>"));
    CHECK_EQ(hoverAt(13, 19), getKeywordHoverDocs("when").value_or("<no docs>"));
}

TEST_CASE_FIXTURE(Fixture, "basic_type_alias_declaration")
{
    auto source = R"(
        type Identity = string
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Identity = string"));
}

TEST_CASE_FIXTURE(Fixture, "type_alias_declaration_with_single_generic")
{
    auto source = R"(
        type Identity<T> = T
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Identity<T> = T"));
}

TEST_CASE_FIXTURE(Fixture, "type_alias_declaration_with_generic_default_value")
{
    auto source = R"(
        type Identity<T = string> = T
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Identity<T = string> = T"));
}

TEST_CASE_FIXTURE(Fixture, "type_alias_declaration_with_multiple_generics")
{
    auto source = R"(
        type Identity<T, U = string> = T
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Identity<T, U = string> = T"));
}

TEST_CASE_FIXTURE(Fixture, "type_alias_declaration_generic_type_pack")
{
    auto source = R"(
        type Identity<T...> = (any) -> T...
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Identity<T...> = (any) -> (T...)"));
}

TEST_CASE_FIXTURE(Fixture, "type_alias_declaration_generic_type_pack_with_default")
{
    auto source = R"(
        type Identity<T... = ...string> = (any) -> T...
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Identity<T... = ...string> = (any) -> (T...)"));
}

TEST_CASE_FIXTURE(Fixture, "complex_type_alias_declaration_with_generics")
{
    auto source = R"(
        type Identity<T, U = number, V... = ...string> = (T, U) -> V...
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Identity<T, U = number, V... = ...string> = (T, U) -> (V...)"));
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_type_table")
{
    auto source = R"(
        --- This is documentation for Foo
        type Foo = {
        }
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{2, 14};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Foo = {  }") + kHoverDocumentationBreaker + "This is documentation for Foo\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_type_table_when_hovering_over_variable_with_type")
{
    auto source = R"(
        --- This is documentation for Foo
        type Foo = {
        }
        local x: Foo = nil
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{4, 14};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "local x: {  }") + kHoverDocumentationBreaker + "This is documentation for Foo\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_member_of_a_type_table")
{
    auto source = R"(
        --- This is documentation for Foo
        type Foo = {
            --- This is a member bar
            bar: string,
        }
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{4, 13};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "string") + kHoverDocumentationBreaker + "This is a member bar\n");
}

TEST_CASE_FIXTURE(Fixture, "documentation_to_the_right_of_a_property")
{
    auto source = R"(
        type Foo = {
            bar: string, --- This is a member bar
            baz: number, -- not documentation
        }
        local x: Foo
        local y = x.bar
        local z = x.baz
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{6, 21};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "string") + kHoverDocumentationBreaker + "This is a member bar\n");

    params.position = lsp::Position{7, 21};
    result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "number"));
}

TEST_CASE_FIXTURE(Fixture, "documentation_a_type_function_put_in_metadata")
{
    // a rebuilt type has its source's docs; a type function can set its own, and only `---` and block comments count
    auto source = R"(
        type function Redoc(t)
            local out = types.copy(t)
            out:setmetadata({ comments = {
                { prefix = "--", message = "not documentation", location = "above" },
                { prefix = "---", message = "Rewritten by Redoc", location = "above" },
            } })
            return out
        end

        --- The original
        type Foo = { bar: string }
        type Redone = Redoc<Foo>
        local x: Redone
        local y = x
    )";

    auto uri = newDocument("foo.luwu", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{14, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    bool documented = result->contents.value.find("Rewritten by Redoc") != std::string::npos;
    bool notTheComment = result->contents.value.find("not documentation") == std::string::npos;
    CHECK_MESSAGE(documented, result->contents.value);
    CHECK_MESSAGE(notTheComment, result->contents.value);
}

TEST_CASE_FIXTURE(Fixture, "doc_references_a_type_function_writes_link_in_the_hover")
{
    // resolved where the type function was called, and the binding line isn't shown
    auto source = R"(
        local fs = { read = 1 }

        type function Documented(t)
            t:setmetadata({ comments = {
                { prefix = "---", message = "Read with [reader]." },
                { prefix = "---", message = "[reader = fs.read]" },
            } })
            return t
        end

        type Doc = Documented<{ x: number }>
        local x: Doc
        local y = x
    )";

    auto uri = newDocument("foo.luwu", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{14, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    const std::string& hover = result->contents.value;
    // `fs.read`'s declaration, line 2 column 22 (the comma may come out percent-encoded)
    bool linked = hover.find("Read with [reader](" + uri.toString() + "#L2") != std::string::npos;
    bool bindingHidden = hover.find("reader = fs.read") == std::string::npos;
    CHECK_MESSAGE(linked, hover);
    CHECK_MESSAGE(bindingHidden, hover);
}

TEST_CASE_FIXTURE(Fixture, "a_method_on_a_union_shows_one_signature")
{
    // each member has its own copy of `check`; the hover shows the one signature the call is checked against
    auto source = R"(
        type A = { tag: "a", check: (self: A, arg: number) -> boolean }
        type B = { tag: "b", check: (self: B, arg: number) -> boolean }
        local v: A | B = nil :: any
        local ok = v:check(1)
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{4, 22};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    const std::string& hover = result->contents.value;
    size_t first = hover.find("arg: number");
    bool once = first != std::string::npos && hover.find("arg: number", first + 1) == std::string::npos;
    CHECK_MESSAGE(once, hover);
}

TEST_CASE_FIXTURE(Fixture, "an_aliases_own_docs_come_above_its_types")
{
    auto source = R"(
        type function Same(t)
            return t
        end

        --- The base
        type Base = { x: number }
        --- The library
        type SomeLibrary = Same<Base>
    )";

    auto uri = newDocument("foo.luwu", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{8, 16};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    const std::string& hover = result->contents.value;
    size_t library = hover.find("The library");
    size_t base = hover.find("The base");
    CHECK_MESSAGE(library != std::string::npos, hover);
    CHECK_MESSAGE(base != std::string::npos, hover);
    CHECK_MESSAGE(library < base, hover);
}

TEST_CASE_FIXTURE(Fixture, "doc_references_to_builtins_link_to_the_library_docs")
{
    // a builtin has no source to link to, so its library's docs; a reference that doesn't resolve reads as code
    auto source = R"(
        --- Splits with [string.split], prints with [print], not [nope]. See [the docs][table].
        local function f() end
        f()
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{3, 8};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    const std::string& hover = result->contents.value;
    CHECK_MESSAGE(hover.find("[string.split](https://luau.org/library#string-library)") != std::string::npos, hover);
    CHECK_MESSAGE(hover.find("[print](https://luau.org/library#global-functions)") != std::string::npos, hover);
    CHECK_MESSAGE(hover.find("not `nope`.") != std::string::npos, hover);
    CHECK_MESSAGE(hover.find("[the docs](https://luau.org/library#table-library)") != std::string::npos, hover);
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_member_of_a_type_table_when_hovering_over_property")
{
    auto source = R"(
        --- This is documentation for Foo
        type Foo = {
            --- This is a member bar
            bar: string,
        }
        local x: Foo
        local y = x.bar
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{7, 21};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "string") + kHoverDocumentationBreaker + "This is a member bar\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_member_of_an_intersected_type_table_when_hovering_over_property")
{
    auto source = R"(
        type A = {
            --- Example sick number
            Hello: number
        }

        type B = {
            --- Example sick string
            Heya: string
        } & A

        local item: B = nil
        print(item.Heya)
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{12, 21};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "string") + kHoverDocumentationBreaker + "Example sick string\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_function")
{
    auto source = R"(
        --- This is documentation for Foo
        function foo()
        end
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{2, 18};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "function foo(): ()") + kHoverDocumentationBreaker + "This is documentation for Foo\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_function_call")
{
    auto source = R"(
        --- This is documentation for Foo
        function foo()
        end
        foo()
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{4, 9};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "function foo(): ()") + kHoverDocumentationBreaker + "This is documentation for Foo\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_type_alias_declarations")
{
    auto source = R"(
        --- The metre (or meter in [US spelling]; symbol: m) is the [base unit] of [length]
        --- in the [International System of Units] (SI)
        export type Meters = number
    )";

    auto uri = newDocument("meters.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{3, 21};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Meters = number") + kHoverDocumentationBreaker +
                                         "The metre (or meter in [US spelling]; symbol: m) is the [base unit] of [length]\n" +
                                         "in the [International System of Units] (SI)\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_type_alias_declarations_of_intersected_tables")
{
    auto source = R"(
        type Foo = {
            foo: "Foo",
        }

        type Bar = {
            bar: "Bar",
        }

        --- The terms foobar (/ˈfuːbɑːr/), foo, bar, baz, qux, quux, and others are used as
        --- metasyntactic variables and placeholder names in computer programming or computer-related documentation
        export type Foobar = Foo & Bar
    )";

    auto uri = newDocument("meters.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{11, 21};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    // The alias is summarised by the names it is written in terms of; the types behind those names
    // follow in the references section underneath the documentation
    checkReferencingHover(result->contents.value, "type Foobar = Bar & Foo",
        "The terms foobar (/ˈfuːbɑːr/), foo, bar, baz, qux, quux, and others are used as\n"
        "metasyntactic variables and placeholder names in computer programming or computer-related documentation\n",
        {"type Foo = {", "type Bar = {"});
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_type_references")
{
    auto source = R"(
        type Foo = {
            foo: "Foo",
        }

        type Bar = {
            bar: "Bar",
        }

        --- This is the intersection of two types
        export type Foobar = Foo & Bar

        function consumer(value: Foobar)
        end
    )";

    auto uri = newDocument("meters.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{12, 36};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    checkReferencingHover(
        result->contents.value, "type Foobar = Bar & Foo", "This is the intersection of two types\n", {"type Foo = {", "type Bar = {"});
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_external_type_references")
{
    auto source = newDocument("types.luau", R"(
        --- This is a type
        export type Value = string
    )");

    auto uri = newDocument("source.luau", R"(
        local Types = require("types.luau")

        local x: Types.Value
    )");

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{3, 25};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Types.Value = string") + kHoverDocumentationBreaker + "This is a type\n");
}

TEST_CASE_FIXTURE(Fixture, "show_type_of_global_variable")
{
    auto source = R"(
        print(DocumentedGlobalVariable)
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 23};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    // Luwu: a global reads as it was introduced, here by the loaded definitions
    CHECK_EQ(result->contents.value, codeBlock("luwu", "declare DocumentedGlobalVariable: number"));
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_global_type_table_from_definitions_file")
{
    auto source = R"(
        local x: DocumentedTable = nil
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 24};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type DocumentedTable = {\n"
                                                       "    member1: string\n"
                                                       "}") +
                                         kHoverDocumentationBreaker + "This is a documented table\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_global_type_table_from_definitions_file_when_hovering_over_variable_with_type")
{
    auto source = R"(
        local x: DocumentedTable = nil
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 14};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "local x: {\n"
                                                       "    member1: string\n"
                                                       "}") +
                                         kHoverDocumentationBreaker + "This is a documented table\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_global_type_table_from_definitions_file_when_hovering_over_property")
{
    auto source = R"(
        local x: DocumentedTable = nil
        local y = x.member1
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{2, 23};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "string") + kHoverDocumentationBreaker + "This is documented member1 of the table\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_a_global_function_call_from_definitions_file")
{
    auto source = R"(
        DocumentedGlobalFunction()
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 20};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value,
        codeBlock("luwu", "function DocumentedGlobalFunction(): number") + kHoverDocumentationBreaker + "This is a documented global function\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_when_hovering_over_class_type_from_definitions_file")
{
    auto source = R"(
        local x: DocumentedClass
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 23};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    checkDocumentedHover(result->contents.value, "extern type DocumentedClass\n    member1: string\n    function function1(self): number\nend",
        kDocumentedClassLink, "This is a documented class\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_when_hovering_over_variable_with_class_type")
{
    auto source = R"(
        local x: DocumentedClass
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 14};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    checkDocumentedHover(result->contents.value, "extern type DocumentedClass\n    member1: string\n    function function1(self): number\nend",
        kDocumentedClassLink, "This is a documented class\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_when_hovering_over_class_type_property")
{
    auto source = R"(
        local x: DocumentedClass
        local y = x.member1
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{2, 23};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    checkDocumentedHover(result->contents.value, "string", "*Field of* " + kDocumentedClassLink, "This is a documented member1 of the class\n");
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_when_hovering_over_class_type_method_call")
{
    auto source = R"(
        local x: DocumentedClass
        local y = x:function1()
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{2, 23};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    checkDocumentedHover(result->contents.value, "function DocumentedClass:function1(): number", "*Method of* " + kDocumentedClassLink,
        "This is a documented function1 of the class\n");
}

// TEST_CASE_FIXTURE(Fixture, "includes_documentation_when_hovering_over_global_variable_from_definitions_file")
//{
//     auto source = R"(
//          print(DocumentedGlobalVariable)
//      )";
//
//     auto uri = newDocument("foo.luau", source);
//
//     lsp::HoverParams params;
//     params.textDocument = lsp::TextDocumentIdentifier{uri};
//     params.position = lsp::Position{1, 23};
//
//     auto result = workspace.hover(params, nullptr);
//     REQUIRE(result);
//     CHECK_EQ(result->contents.value,
//         codeBlock("luwu", "type DocumentedGlobalVariable = number") + kHoverDocumentationBreaker + "This is a documented global variable\n");
// }

TEST_CASE_FIXTURE(Fixture, "includes_documentation_when_all_parts_of_union_point_to_same_location")
{
    auto uri = newDocument("foo.luau", R"(
        type BaseNode<HOS> = {
	        --[[
		        Indicates if the node has only a single supporter, this is purely internal
		        and only used by `object_tree.closest_empty_node`,
		        as an optimization for trees that have a taper type of "Flat" or "Slope".
	        ]]
	        has_one_supporter: HOS,
        }

        export type Node = BaseNode<true> | BaseNode<false>

        local x: Node = {} :: any

        x.has_one_supporter
    )");

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{14, 17}; // 'x.has_one_supporter'

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", FFlag::LuauSolverV2 ? "boolean" : "false | true") + kHoverDocumentationBreaker +
                                         "Indicates if the node has only a single supporter, this is purely internal\n"
                                         "and only used by `object_tree.closest_empty_node`,\n"
                                         "as an optimization for trees that have a taper type of \"Flat\" or \"Slope\".\n");
}

TEST_CASE_FIXTURE(Fixture, "handles_type_references_without_types_graph")
{
    auto source = newDocument("types.luau", R"(
        --- This is a type
        export type Value = string
    )");

    auto uri = newDocument("source.luau", R"(
        local Types = require("types.luau")

        local x: Types.Value
    )");

    // This test explicitly expects type graphs to not be retained (i.e., the required module scope was cleared)
    // We should still be able to find the type references.
    workspace.checkSimple(workspace.fileResolver.getModuleName(uri), /* cancellationToken= */ nullptr);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{3, 25};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "type Types.Value = string") + kHoverDocumentationBreaker + "This is a type\n");
}

TEST_CASE_FIXTURE(Fixture, "hover_respects_cancellation")
{
    auto cancellationToken = std::make_shared<Luau::FrontendCancellationToken>();
    cancellationToken->cancel();

    auto document = newDocument("a.luau", "local x = 1");
    CHECK_THROWS_AS(workspace.hover(lsp::HoverParams{{{document}}}, cancellationToken), RequestCancelledException);
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_comment_inside_local_function_body_does_not_show_function_type")
{
    auto [source, marker] = sourceWithMarker(R"(
        local function add1(n: number): number
            -- hovering | over me should not show function type
            return n + 1
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    CHECK_FALSE(result.has_value());
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_comment_inside_global_function_body_does_not_show_function_type")
{
    auto [source, marker] = sourceWithMarker(R"(
        function add1(n: number): number
            -- hovering | over me should not show function type
            return n + 1
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    CHECK_FALSE(result.has_value());
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_comment_inside_anonymous_function_body_does_not_show_function_type")
{
    auto [source, marker] = sourceWithMarker(R"(
        local add1 = function(n: number): number
            -- hovering | over me should not show function type
            return n + 1
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    CHECK_FALSE(result.has_value());
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_whitespace_inside_function_body_does_not_show_function_type")
{
    auto [source, marker] = sourceWithMarker(R"(
        local function add1(n: number): number
          |  return n + 1
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    CHECK_FALSE(result.has_value());
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_base_table_member_of_setmetatable_type")
{
    auto source = R"(
        local meta = {
            __index = {
                --- Documentation for prop_b.
                prop_b = "hello",
            }
        }

        local obj = setmetatable({
            --- Documentation for prop_a.
            prop_a = "world",
        }, meta)

        local y = obj.prop_a
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{13, 22};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("Documentation for prop_a.") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "includes_documentation_for_index_member_of_setmetatable_type")
{
    auto source = R"(
        local meta = {
            __index = {
                --- Documentation for prop_b.
                prop_b = "hello",
            }
        }

        local obj = setmetatable({
            --- Documentation for prop_a.
            prop_a = "world",
        }, meta)

        local y = obj.prop_b
    )";

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{13, 22};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("Documentation for prop_b.") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_const_class_property_shows_const")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Cat
            public const |name: string

            function __init(self, name: string)
                self.name = name
            end
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "public const name: string"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_optional_expected_function_shows_question_mark")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        trait Equips
            expect public function |equipped?(self): boolean
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_NE(result->contents.value.find("equipped?("), std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_class_keyword_of_exported_class_shows_export_class_docs")
{
    // Regression test: `export class Foo ... end` used to record the location of `export` (not
    // `class`) as AstStatClass::keywordLocation, so hovering the literal `class` keyword found no
    // match here and hovering `export` matched against text that isn't in hovers.json --
    // in both cases, nothing showed up. `export class` is documented as the one thing it is, so
    // either half of it hovers to the same docs.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        export cl|ass Cat
            name: string

            function __init(self, name: string)
                self.name = name
            end
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, getKeywordHoverDocs("export_class"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_class_name_shows_class_value_summary_with_constructor")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class |Cat
            public const name: string
            private age: number

            function __init(self, name: string, age: number)
                self.name = name
                self.age = age
            end

            public function meow(self): string
                return self.name
            end
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("class Cat(name: string, age: number)") != std::string::npos);
    CHECK(result->contents.value.find("object of") == std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_private_before_primary_constructor_shows_private_constructor_docs")
{
    // The `private` between a class's name and its primary constructor's parameter list qualifies
    // the constructor, not the class or a field, so it must not fall back to the plain `private`
    // docs -- those describe something else entirely at this position.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Particle pri|vate (
            public position: Vector2,
            public velocity: Vector2,
            private mass: number
        )
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, getKeywordHoverDocs("primary_constructor_private"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_public_before_primary_constructor_shows_public_constructor_docs")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Seal pub|lic (name: string)
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, getKeywordHoverDocs("primary_constructor_public"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_public_primary_constructor_parameter_shows_param_docs")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Particle private (
            pub|lic position: Vector2,
            public velocity: Vector2,
            private mass: number
        )
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, getKeywordHoverDocs("primary_constructor_param_public"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_private_primary_constructor_parameter_shows_param_docs")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Particle private (
            public position: Vector2,
            public velocity: Vector2,
            priv|ate mass: number
        )
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, getKeywordHoverDocs("primary_constructor_param_private"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_const_primary_constructor_parameter_shows_param_const_docs")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class SshKey private (
            public co|nst public_key: string,
            private const private_key: string
        )
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, getKeywordHoverDocs("primary_constructor_param_const"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_class_name_with_primary_constructor_shows_positional_constructor")
{
    // A primary constructor is a terser spelling of `function __init`, so the summary should show
    // the same positional argument list -- not the `Name{ field = value }` table-literal shape a
    // class with no constructor at all gets.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class |Particle(position: number, velocity: number)
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("class Particle(position: number, velocity: number)") != std::string::npos);
    CHECK(result->contents.value.find("{") == std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_object_of_class_with_primary_constructor_lists_parameter_fields")
{
    // The fields of this class are declared entirely by its primary constructor's parameters --
    // they're not AstClassMembers at all, so the summary has to pick them up from the constructor.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Particle private (
            public position: number,
            public velocity: number,
            private mass: number
        )
            public function spawn(): Particle
                return Particle(0, 0, 1)
            end
        end

        const |particle = Particle.spawn()
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("public position: number") != std::string::npos);
    CHECK(result->contents.value.find("public velocity: number") != std::string::npos);
    // `mass` is private, so it has no business showing up in a summary of the public API surface.
    CHECK(result->contents.value.find("mass") == std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_primary_constructor_parameter_name_shows_the_field_it_declares")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Particle private (
            public position: number,
            public vel|ocity: number,
            private mass: number
        )
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "public velocity: number"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_private_const_primary_constructor_parameter_name_shows_qualifiers")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class SshKey private (
            public const public_key: string,
            private const priv|ate_key: string
        )
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "private const private_key: string"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_unannotated_primary_constructor_parameter_name_shows_inferred_type")
{
    // No annotation on the parameter, so the field's type has to be read back off the class's own
    // instance type rather than off an AstType node that doesn't exist.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Point(x, |y)
        end

        const point = Point(1, 2)
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("public y") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "class_summary_lists_all_fields_before_any_function")
{
    // Source order puts a static function first and interleaves a method between the fields; the
    // summary should still read fields-then-functions, with the static function ahead of the
    // instance methods.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class |Vector2
            function zero(): Vector2
                return Vector2 { x = 0, y = 0 }
            end

            x: number

            function add(self, other: Vector2): Vector2
                return Vector2 { x = self.x + other.x, y = self.y + other.y }
            end

            y: number

            function __init(self, x: number, y: number)
                self.x = x
                self.y = y
            end
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);

    auto x = result->contents.value.find("x: number");
    auto y = result->contents.value.find("y: number");
    auto zero = result->contents.value.find("function zero");
    auto add = result->contents.value.find("function add");
    REQUIRE(x != std::string::npos);
    REQUIRE(y != std::string::npos);
    REQUIRE(zero != std::string::npos);
    REQUIRE(add != std::string::npos);

    CHECK(x < y);
    CHECK(y < zero);
    CHECK(zero < add);
}

TEST_CASE_FIXTURE(Fixture, "class_value_summary_shows_private_members_but_object_summary_hides_them")
{
    // The class value is hovered from inside the scope its privates are reachable in, so hiding
    // them there makes the summary lie about the class's shape; an object is typically held from
    // outside that scope, where they aren't reachable at all.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, classMarker] = sourceWithMarker(R"(
        class |Particle private (
            public position: number,
            private mass: number
        )
            public function spawn(): Particle
                return Particle(0, 1)
            end

            private function decay(self): number
                return self.mass
            end
        end

        const particle = Particle.spawn()
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = classMarker;

    auto classResult = workspace.hover(params, nullptr);
    REQUIRE(classResult);
    CHECK(classResult->contents.value.find("public position: number") != std::string::npos);
    CHECK(classResult->contents.value.find("private mass: number") != std::string::npos);
    CHECK(classResult->contents.value.find("private function decay") != std::string::npos);

    auto [objectSource, objectMarker] = sourceWithMarker(R"(
        class Particle private (
            public position: number,
            private mass: number
        )
            public function spawn(): Particle
                return Particle(0, 1)
            end

            private function decay(self): number
                return self.mass
            end
        end

        const |particle = Particle.spawn()
    )");

    auto objectUri = newDocument("bar.luau", objectSource);
    params.textDocument = lsp::TextDocumentIdentifier{objectUri};
    params.position = objectMarker;

    auto objectResult = workspace.hover(params, nullptr);
    REQUIRE(objectResult);
    CHECK(objectResult->contents.value.find("public position: number") != std::string::npos);
    CHECK(objectResult->contents.value.find("mass") == std::string::npos);
    CHECK(objectResult->contents.value.find("decay") == std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "class_summary_marks_a_private_primary_constructor_in_the_header")
{
    // Without the `private`, the header reads as an invitation to call `ParticleSystem(...)` --
    // which would fail at runtime -- and makes the `new` factory below it look redundant.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class |ParticleSystem private (gravity: number, particles: number)
            private particles
            private gravity

            public function new(gravity: number): ParticleSystem
                return ParticleSystem(gravity, 0)
            end
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("class ParticleSystem private (") != std::string::npos);
    // Restated in the class body as private, so they're fields of the class and must be listed
    // as such -- the header's parameter list is the constructor's signature, not the class's shape.
    CHECK(result->contents.value.find("private particles") != std::string::npos);
    CHECK(result->contents.value.find("private gravity") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "generic_class_value_summary_shows_its_generic_parameters")
{
    // The class value is the factory, not an instance, so it has nothing instantiated to print and
    // used to render as a bare `class List` -- leaving the `{T}` in its own constructor signature
    // and field lines referring to a parameter the header never introduced.
    ScopedFastFlag sffs[] = {
        {FFlag::LuwuClasses, true}, {FFlag::LuwuGenericNominals, true}};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class |List<T> private (inner: { T })
            private inner

            public function new(): List<T>
                return List({})
            end
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("class List<T> private (") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "primary_constructor_parameter_hover_uses_visibility_restated_in_the_class_body")
{
    // The parameter list is bare here, so the parameter's own qualifiers say "public" by default --
    // but the class body restates the field as private, and that restatement is the declaration.
    ScopedFastFlag sffs[] = {
        {FFlag::LuwuClasses, true}, {FFlag::LuwuGenericNominals, true}};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class List<T> private (in|ner: { T })
            private inner
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "private inner: { T }"));
}

TEST_CASE_FIXTURE(Fixture, "primary_constructor_parameter_hover_prefers_its_own_qualifier_over_the_body")
{
    // The other direction: an explicit qualifier on the parameter is the declaration, and a
    // restatement in the body may only agree with it (the parser rejects a contradiction).
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Frame private (
            private const na|me: string,
            private size: number
        )
            private name
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_EQ(result->contents.value, codeBlock("luwu", "private const name: string"));
}

TEST_CASE_FIXTURE(Fixture, "class_summary_works_for_a_class_required_from_another_module")
{
    // The summary is built from the class's AST, which is in the module that declared it -- this
    // used to bail out whenever that wasn't the module being hovered in, so a class reached through
    // a require (the ordinary way to use one) fell back to printing just its name.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    // Written to disk as well as opened, because resolving `require("./list")` looks for the file
    auto list = R"(
        export class List private (inner: { number })
            private inner

            public function new(): List
                return List({})
            end

            public function len(self): number
                return #self.inner
            end
        end

        return { List = List }
    )";
    tempDir.write_child("list.luau", list);
    newDocument("list.luau", list);

    auto [source, marker] = sourceWithMarker(R"(
        local |List = require("./list").List
    )");
    auto uri = newDocument("main.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("class List private (") != std::string::npos);
    CHECK(result->contents.value.find("private inner") != std::string::npos);
    CHECK(result->contents.value.find("function new") != std::string::npos);
    CHECK(result->contents.value.find("function len") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hover_includes_summary_of_class_referenced_by_the_type")
{
    // A class referenced inside a hovered type (here, one side of a union) prints as a bare name --
    // the summary below the type is the only place its shape shows up, same as a `where` clause
    // does for a type alias.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Cat(name: string)
            public function meow(self): string
                return self.name
            end
        end

        local |pet: Cat | string = "none"
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("local pet: Cat | string") != std::string::npos);
    CHECK(result->contents.value.find("class Cat\n    name: string\n    function meow(self): string\nend") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hover_includes_summary_of_extern_type_referenced_by_the_type")
{
    auto [source, marker] = sourceWithMarker(R"(
        local function |make(): DocumentedClass?
            return nil
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("extern type DocumentedClass\n    member1: string\n    function function1(self): number\nend") !=
          std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hover_truncates_summaries_of_referenced_classes_more_than_the_hovered_class")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
        class Point(a: number, b: number, c: number, d: number, e: number)
        end

        local function |make(): Point?
            return nil
        end
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK(result->contents.value.find("class Point\n    a: number\n    b: number\n    c: number\n    -- ⋯ 2 more members\nend") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hover_truncates_large_where_clause_tables_without_unbalancing_brackets")
{
    // ToString's maxTypeLength drops every emit past the limit, closing brackets included -- a large
    // alias in a `where` clause used to be cut off mid-signature, leaving an unclosed `{`/`(` that
    // broke highlighting of everything after it in the hover.
    std::string alias = "type Library = {\n";
    for (int i = 0; i < 40; i++)
        alias += "    function_number_" + std::to_string(i) + ": (first_argument: number, second_argument: string?) -> boolean,\n";
    alias += "}\n";

    auto [source, marker] = sourceWithMarker(alias + R"(
        local |lib: { inner: Library } = nil :: any
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    const std::string& hover = result->contents.value;
    CHECK(hover.find("type Library = {") != std::string::npos);
    CHECK(hover.find("-- ⋯ ") != std::string::npos);
    CHECK(hover.find("more properties\n}") != std::string::npos);
    CHECK(hover.find("TRUNCATED") == std::string::npos);
}

/// The global `object` and `class` type bindings only exist when the class flags are on at the
/// moment globals are registered -- which Fixture does in its own constructor, before a
/// ScopedFastFlag declared in the test body would have run. Setting them in a base class gets them
/// on first.
struct ClassFlags
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag solverV2{FFlag::LuauSolverV2, true};
};

struct ClassFixture
    : ClassFlags
    , Fixture
{
};

TEST_CASE_FIXTURE(ClassFixture, "hovering_over_the_object_type_doesnt_call_it_an_extern_type")
{
    // `object` and `class` are the roots of the class hierarchy. They reuse the ExternType
    // representation internally, but they aren't userdata and nobody declared them as extern types,
    // so "extern type object end" would be a lie about the language.
    auto [source, marker] = sourceWithMarker(R"(
        class Item
        end

        type ItemObject = obj|ect
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    const std::string& hover = result->contents.value;
    CHECK(hover.find("extern type") == std::string::npos);
    CHECK(hover.find("object") != std::string::npos);
}

TEST_CASE_FIXTURE(ClassFixture, "hovering_over_the_class_type_doesnt_call_it_an_extern_type")
{
    auto [source, marker] = sourceWithMarker(R"(
        class Item
        end

        type ItemClass = cla|ss<Item>
    )");

    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    const std::string& hover = result->contents.value;
    CHECK(hover.find("extern type") == std::string::npos);
    CHECK(hover.find("class") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "implements_entry_shows_the_members_documentation")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    // `implements luwon.data` is documented the same way
    auto uri = newDocument("foo.luwu", R"(
trait Named
    expect public name: string
end
type Traits = {
    --- The trait for named things
    Named: trait<Named>,
}
const traits: Traits = { Named = Named }
class Cat(public name: string) implements traits.Named end
)");

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{9, 50};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_NE(result->contents.value.find("The trait for named things"), std::string::npos);
    CHECK_EQ(result->contents.value.find("A trait's value"), std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "class_and_trait_hovers_reference_their_traits")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    auto uri = newDocument("foo.luau", R"(
trait Named
    expect public name: string
end
trait Greets needs Named
    function greet(self): string
        return self.name
    end
end
class Cat(public name: string) implements Greets end
local c = Cat("a")
local g: Greets = c
)");

    auto hoverAt = [&](lsp::Position position)
    {
        lsp::HoverParams params;
        params.textDocument = lsp::TextDocumentIdentifier{uri};
        params.position = position;
        auto result = workspace.hover(params, nullptr);
        REQUIRE(result);
        return result->contents.value;
    };

    std::string named = "[`Named`](" + uri.toString() + "#L2)";
    std::string greets = "[`Greets`](" + uri.toString() + "#L5)";

    // A trait references the traits it needs
    CHECK_NE(hoverAt({4, 7}).find("*References* " + named), std::string::npos);
    // A class references the traits it implements, including those implied through `needs`
    CHECK_NE(hoverAt({9, 7}).find("*References* " + greets + " · " + named), std::string::npos);
    CHECK_NE(hoverAt({10, 11}).find("*References* " + greets + " · " + named), std::string::npos);
    // An object of it says which traits it implements, on a line of its own: the hovered type doesn't mention them.
    // Only the most specific of them, though -- `Named` comes with `Greets`.
    std::string object = hoverAt({10, 6});
    CHECK_NE(object.find("*Implements* " + greets), std::string::npos);
    CHECK_EQ(object.find(greets + " · " + named), std::string::npos);
    CHECK_EQ(object.find("*References*"), std::string::npos);
    // A value typed as a trait just names it, `needs` and all being in its summary
    std::string traitTyped = hoverAt({11, 6});
    CHECK_NE(traitTyped.find("*This object implements* " + greets), std::string::npos);
    CHECK_EQ(traitTyped.find(named + " ·"), std::string::npos);
    CHECK_EQ(traitTyped.find("*References*"), std::string::npos);
}

/// `class.implements` only exists, and only carries its refinement, when the trait flags are on as the globals are
/// registered -- which Fixture does in its constructor, before a ScopedFastFlag in the test body would have run.
struct RefinementFlags : ClassFlags
{
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ScopedFastFlag classLibrary{FFlag::LuauAllowGlobalDeclarationToBeCalledClass, true};
    ScopedFastFlag userDefinedRefinements{FFlag::DebugLuwuUserDefinedRefinements, true};
};

struct RefinementFixture
    : RefinementFlags
    , Fixture
{
};

TEST_CASE_FIXTURE(RefinementFixture, "implements_luwon_data_shows_its_documentation")
{
    client->documentation["@luau/global/luwon.data"] = Luau::BasicDocumentation{"How a class is built from data files"};

    // The trait's own docs, not what a trait is
    auto uri = newDocument("foo.luwu", R"(
class Semver(public major: number) implements luwon.data
end
)");

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = lsp::Position{1, 52};

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    CHECK_NE(result->contents.value.find("How a class is built from data files"), std::string::npos);
    CHECK_EQ(result->contents.value.find("A trait's value"), std::string::npos);
}

TEST_CASE_FIXTURE(RefinementFixture, "hover_says_what_a_function_refines")
{
    auto uri = newDocument("foo.luau", R"(
trait FilesystemPath end
class Path implements FilesystemPath
    @[truthy(self, FilesystemPath)]
    function is_filesystem_path(self)
        return class.implements(self, FilesystemPath)
    end
end
local is = class.implements
local which = typeof
local plain = Path
)");

    auto hoverAt = [&](lsp::Position position)
    {
        lsp::HoverParams params;
        params.textDocument = lsp::TextDocumentIdentifier{uri};
        params.position = position;
        auto result = workspace.hover(params, nullptr);
        REQUIRE(result);
        return result->contents.value;
    };

    // A user-defined refinement names the parameter it narrows and what it narrows it to
    CHECK_NE(hoverAt({4, 16}).find("*Refines* `self` into [`FilesystemPath`](" + uri.toString() + "#L2)"), std::string::npos);

    // `class.implements` refines by the callee's type, so a binding of it says the same thing
    CHECK_NE(hoverAt({5, 22}).find("*Refines* `o` into an object of `t`"), std::string::npos);
    CHECK_NE(hoverAt({8, 7}).find("*Refines* `o` into an object of `t`"), std::string::npos);

    // `typeof` refines by how the call is written, against the string its result is compared with
    CHECK_NE(hoverAt({9, 14}).find("*Refines* `value` into the type its result is compared with"), std::string::npos);

    // Nothing is said about a function that refines nothing, or about something that isn't one
    CHECK_EQ(hoverAt({10, 7}).find("*Refines*"), std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hover_breaks_a_long_implements_list_across_lines")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
trait FilesystemPath end
trait DefaultPathComponents end
trait PathJoining end
trait PathCloning end
class Directory|Path(components: { string }) implements FilesystemPath, DefaultPathComponents, PathJoining, PathCloning
end
)");
    auto uri = newDocument("foo.luau", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = workspace.hover(params, nullptr);
    REQUIRE(result);
    const std::string& hover = result->contents.value;

    // The list runs past the hover's width on one line, so it's laid out under the clause that introduced it
    CHECK_NE(hover.find("class DirectoryPath(components: { string }) implements\n"
                        "    FilesystemPath,\n"
                        "    DefaultPathComponents,\n"
                        "    PathJoining,\n"
                        "    PathCloning\n"),
        std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hover_can_expand_the_traits_of_what_it_is_about")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    auto uri = newDocument("foo.luau", R"(
trait Named
    expect public name: string
    function describe(self): string
        return self.name
    end
end
trait Greets needs Named
    function greet(self): string
        return self.name
    end
end
class Cat(public name: string) implements Greets end
local c = Cat("a")
local g: Greets = c
local plain = 1
)");

    auto hoverAt = [&](lsp::Position position, std::optional<bool> showTraits)
    {
        lsp::HoverParams params;
        params.textDocument = lsp::TextDocumentIdentifier{uri};
        params.position = position;
        params.showTraits = showTraits;
        auto result = workspace.hover(params, nullptr);
        REQUIRE(result);
        return *result;
    };

    const lsp::Position cat{12, 7};
    const lsp::Position catObject{13, 6};
    const lsp::Position greets{7, 7};
    const lsp::Position greetsObject{14, 6};

    // The class names its traits either way, but only shows what they hold when asked
    auto hidden = hoverAt(cat, false);
    CHECK_NE(hidden.contents.value.find("class Cat(name: string) implements Greets"), std::string::npos);
    CHECK_EQ(hidden.contents.value.find("trait Greets"), std::string::npos);
    CHECK_EQ(hidden.canShowTraits, true);
    CHECK_EQ(hidden.canHideTraits, false);

    auto shown = hoverAt(cat, true);
    CHECK_NE(shown.contents.value.find("trait Greets needs Named"), std::string::npos);
    CHECK_NE(shown.contents.value.find("trait Named"), std::string::npos);
    CHECK_EQ(shown.canShowTraits, false);
    CHECK_EQ(shown.canHideTraits, true);

    // An object of the class, and the trait itself: a trait's traits are the ones it needs
    CHECK_NE(hoverAt(catObject, true).contents.value.find("trait Named"), std::string::npos);
    CHECK_NE(hoverAt(greets, true).contents.value.find("trait Named"), std::string::npos);
    CHECK_EQ(hoverAt(greets, true).canHideTraits, true);
    CHECK_EQ(hoverAt(greets, false).canShowTraits, true);
    // ...and so are an object of it: what it's known to implement
    CHECK_NE(hoverAt(greetsObject, true).contents.value.find("trait Named"), std::string::npos);
    CHECK_EQ(hoverAt(greetsObject, false).canShowTraits, true);

    // A trait's summary lists what it gets from the traits it needs, the way a class's lists what it implements:
    // what they provide, and what they expect of whoever implements it
    const std::string& greetsSummary = hoverAt(greets, false).contents.value;
    CHECK_NE(greetsSummary.find("function describe(self): string  -- from Named"), std::string::npos);
    CHECK_NE(greetsSummary.find("expect name: string  -- from Named"), std::string::npos);

    // Nothing to show for something with no traits at all, and nothing is said about them unless the request asked
    auto plain = hoverAt({15, 7}, false);
    CHECK_EQ(plain.canShowTraits, false);
    CHECK_EQ(plain.canHideTraits, false);

    auto unspecified = hoverAt(cat, std::nullopt);
    CHECK_EQ(unspecified.contents.value, hidden.contents.value);
    CHECK_FALSE(unspecified.canShowTraits);
    CHECK_FALSE(unspecified.canHideTraits);
}

TEST_CASE_FIXTURE(Fixture, "hover_verbosity_controls_what_the_hover_expands")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    auto [source, marker] = sourceWithMarker(R"(
type Point = { x: number, y: number }
class Shapes
    function a(self) end
    function b(self) end
    function c(self) end
    function d(self) end
    function e(self) end
    function f(self) end
    function g(self) end
end
local function origin(): Point
    return { x = 0, y = 0 }
end
local p = orig|in()
local s = Shapes()
)");
    auto uri = newDocument("foo.luau", source);

    auto hoverAt = [&](lsp::Position position, std::optional<lsp::HoverVerbosity> verbosity)
    {
        lsp::HoverParams params;
        params.textDocument = lsp::TextDocumentIdentifier{uri};
        params.position = position;
        params.verbosity = verbosity;
        auto result = workspace.hover(params, nullptr);
        REQUIRE(result);
        return *result;
    };

    // Low links the alias without expanding it; medium expands it too
    auto low = hoverAt(marker, lsp::HoverVerbosity::Low);
    CHECK_NE(low.contents.value.find("*References* [`Point`]"), std::string::npos);
    CHECK_EQ(low.contents.value.find("type Point ="), std::string::npos);
    CHECK_EQ(low.canIncreaseVerbosity, true);
    CHECK_EQ(low.canDecreaseVerbosity, false);

    auto medium = hoverAt(marker, lsp::HoverVerbosity::Medium);
    CHECK_NE(medium.contents.value.find("type Point ="), std::string::npos);
    CHECK_EQ(medium.canDecreaseVerbosity, true);
    // Nothing more to show for so small a type
    CHECK_EQ(medium.canIncreaseVerbosity, false);

    // A class value's own summary is cut short below high
    lsp::Position shapes{15, 11};
    auto shortSummary = hoverAt(shapes, lsp::HoverVerbosity::Medium);
    CHECK_EQ(shortSummary.contents.value.find("function g("), std::string::npos);
    CHECK_EQ(shortSummary.canIncreaseVerbosity, true);
    auto fullSummary = hoverAt(shapes, lsp::HoverVerbosity::High);
    CHECK_NE(fullSummary.contents.value.find("function g("), std::string::npos);
    CHECK_EQ(fullSummary.canIncreaseVerbosity, false);
    CHECK_EQ(fullSummary.canDecreaseVerbosity, true);

    // Without a requested verbosity, `hover.verbosity` applies and nothing is said about the others
    auto unspecified = hoverAt(marker, std::nullopt);
    CHECK_EQ(unspecified.contents.value, medium.contents.value);
    CHECK_FALSE(unspecified.canIncreaseVerbosity);
    CHECK_FALSE(unspecified.canDecreaseVerbosity);
}

// Luwu: the hover on a call's function at -O2 says when the compiler inlines that call
static std::string hoverAt(Fixture& fixture, const std::string& source, lsp::Position position)
{
    auto uri = fixture.newDocument("inline.luwu", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = position;

    auto result = fixture.workspace.hover(params, nullptr);
    return result ? result->contents.value : "";
}

TEST_CASE_FIXTURE(Fixture, "hover_says_when_a_call_is_inlined")
{
    std::string source = R"(--!optimize 2
local function add(a: number, b: number): number
    return a + b
end
local function first(...: number): number
    return (...)
end
print(add(1, 2), first(3))
)";

    CHECK(hoverAt(*this, source, {7, 7}).find("*(inlined)*") != std::string::npos);
    // A variadic function is never inlined, which gets no note
    CHECK(hoverAt(*this, source, {7, 18}).find("inlined") == std::string::npos);
    // Nor does the declaration
    CHECK(hoverAt(*this, source, {1, 16}).find("inlined") == std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hover_says_nothing_about_inlining_below_o2")
{
    std::string source = R"(local function add(a: number, b: number): number
    return a + b
end
print(add(1, 2))
)";

    CHECK(hoverAt(*this, source, {3, 7}).find("inlined") == std::string::npos);
}

// The collections library is declared with the builtins, so its flags are on before the Fixture is built
struct CollectionsFlags : ClassFlags
{
    ScopedFastFlag collections{FFlag::DebugLuwuBuiltinClasses, true};
    ScopedFastFlag tryExpressions{FFlag::DebugLuwuTryExpressions, true};
    ScopedFastFlag nonePrimitive{FFlag::LuwuNonePrimitive, true};
    ScopedFastFlag declareStatements{FFlag::LuwuDeclareStatements, true};
    ScopedFastFlag genericNominals{FFlag::LuwuGenericNominals, true};
};

struct CollectionsFixture
    : CollectionsFlags
    , Fixture
{
};

TEST_CASE_FIXTURE(CollectionsFixture, "result_pattern_binding_hovers_with_its_type")
{
    ScopedFastFlag matchExpressions{FFlag::DebugLuwuMatchExpressions, true};

    std::string source = R"(local result: Ok<number> | Err<string> = Err("x")
if result is Err(message) then
    print(message)
end
)";

    // where the pattern declares it, not just where it's read
    std::string hover = hoverAt(*this, source, {1, 18});
    INFO(hover);
    CHECK(hover.find("message: string") != std::string::npos);
}

TEST_CASE_FIXTURE(CollectionsFixture, "hover_names_a_result_instead_of_expanding_it")
{
    std::string source = R"(type Problem = { message: string }
const function reader(path: string): string ! Problem
    return path
end
const result = try reader("main.luau")
)";

    std::string hover = hoverAt(*this, source, {4, 8});
    INFO(hover);
    CHECK(hover.find("const result: Result<string, Problem | unknown>") != std::string::npos);
    CHECK(hover.find("Ok<string> |") == std::string::npos);
    CHECK(hover.find("| Ok<string>") == std::string::npos);

    // The user's own type comes before the note on the builtin classes, which elides their functions
    size_t problem = hover.find("type Problem = ");
    size_t note = hover.find("-- Result<string, Problem | unknown> is one of the builtin classes");
    REQUIRE(problem != std::string::npos);
    REQUIRE(note != std::string::npos);
    CHECK(problem < note);
    CHECK(hover.find("public const value: string") != std::string::npos);
    CHECK(hover.find("public const error: Problem | unknown") != std::string::npos);
    CHECK(hover.find("public function expect") == std::string::npos);
}

TEST_CASE_FIXTURE(CollectionsFixture, "hover_names_an_option_in_a_signature")
{
    std::string source = R"(type Thing = { name: string }
const function finder(name: string): Option<Thing>
    return none
end
const found = finder("x")
)";

    std::string signature = hoverAt(*this, source, {1, 16});
    INFO(signature);
    CHECK(signature.find("function finder(name: string): Option<Thing>") != std::string::npos);

    std::string hover = hoverAt(*this, source, {4, 7});
    INFO(hover);
    CHECK(hover.find("const found: Option<Thing>") != std::string::npos);
    CHECK(hover.find("-- Option<Thing> is none or the builtin class Some") != std::string::npos);
    CHECK(hover.find("type Thing = ") < hover.find("-- Option<Thing>"));
}

TEST_SUITE_END();

// Luwu Traits (rfcs/classes/traits.md): placement modifiers and the words of `inherit(...)`
static std::string hoverAtMarker(Fixture& fixture, const std::string& code)
{
    auto [source, marker] = sourceWithMarker(code);
    auto uri = fixture.newDocument("foo.luwu", source);

    lsp::HoverParams params;
    params.textDocument = lsp::TextDocumentIdentifier{uri};
    params.position = marker;

    auto result = fixture.workspace.hover(params, nullptr);
    return result ? result->contents.value : "";
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_placement_modifiers_shows_their_docs")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    CHECK_EQ(hoverAtMarker(*this, "class Box\n    public st|atic zero = 0\nend\n"), getKeywordHoverDocs("static"));
    CHECK_EQ(hoverAtMarker(*this, "class Box\n    public sha|red count = 0\nend\n"), getKeywordHoverDocs("shared"));
    CHECK_EQ(hoverAtMarker(*this, "trait Meow\n    public o|wn cats = 2\nend\n"), getKeywordHoverDocs("own"));
    CHECK_EQ(hoverAtMarker(*this, "trait Meow\n    public inh|erit(traits) cats = 2\nend\n"), getKeywordHoverDocs("inherit"));
    CHECK_EQ(hoverAtMarker(*this, "trait Meow\n    public inherit(tra|its) cats = 2\nend\n"), getKeywordHoverDocs("inherit_traits"));
    CHECK_EQ(hoverAtMarker(*this, "trait Meow\n    public inherit(own & cla|sses) cats = 2\nend\n"), getKeywordHoverDocs("inherit_classes"));
    CHECK_NE(
        hoverAtMarker(*this, "trait Meow\n    public inherit(objects) function pu|rr(self) end\nend\n").find("inherit(objects) "),
        std::string::npos
    );
    CHECK_EQ(hoverAtMarker(*this, "trait Meow\n    public inherit(obj|ects) function purr(self) end\nend\n"), getKeywordHoverDocs("inherit_objects"));
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_static_field_shows_its_placement_and_type")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    std::string hover = hoverAtMarker(*this, "class Box(public value: number)\n    public static ze|ro = Box(0)\nend\n");
    CHECK_NE(hover.find("public static zero: Box"), std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "class_summary_lists_static_and_shared_fields_with_their_placement")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    std::string hover = hoverAtMarker(*this, "class B|ox(public value: number)\n    public static zero = Box(0)\n    public shared count = 3\nend\n");
    CHECK_NE(hover.find("public static zero: Box"), std::string::npos);
    CHECK_NE(hover.find("public shared count: number"), std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "hovering_over_trait_field_placed_with_inherit_shows_it")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    std::string hover = hoverAtMarker(*this, "trait Meow\n    public inherit(traits) ca|ts = 2\nend\n");
    CHECK_NE(hover.find("public inherit(traits) cats: number"), std::string::npos);
}
