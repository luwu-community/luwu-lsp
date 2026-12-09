#include "doctest.h"
#include "Fixture.h"
#include "LSP/SemanticTokens.hpp"
#include "Flags.hpp"

LUAU_FASTFLAG(LuwuClasses)
LUAU_FASTFLAG(LuwuTraits)
LUAU_FASTFLAG(LuwuIfLocal)
LUAU_FASTFLAG(LuwuTableComprehensions)
LUAU_FASTFLAG(LuwuDoExpr)
LUAU_FASTFLAG(LuwuInLuwuDocs)
LUAU_FASTFLAG(LuwuDestructuring)
LUAU_FASTFLAG(LuwuDeclareStatements)
LUAU_FASTFLAG(DebugLuwuMatchExpressions)
LUAU_FASTFLAG(DebugLuwuBundles)
LUAU_FASTFLAG(LuwuGenericNominals)

TEST_SUITE_BEGIN("SemanticTokens");

std::optional<SemanticToken> getSemanticToken(const std::vector<SemanticToken>& tokens, const Luau::Position& start)
{
    for (const auto& token : tokens)
        if (token.start == start)
            return token;
    return std::nullopt;
}

TEST_CASE_FIXTURE(Fixture, "explicit_self_method_has_method_semantic_token")
{
    check(R"(
        type myClass = {
            foo: (self: myClass) -> ()
        }
        local a: myClass = nil
        a:foo()
    )");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    REQUIRE(!tokens.empty());

    auto token = getSemanticToken(tokens, Luau::Position{5, 10});
    REQUIRE(token);
    CHECK_EQ(token->tokenType, lsp::SemanticTokenTypes::Method);
    CHECK_EQ(token->tokenModifiers, lsp::SemanticTokenModifiers::None);
}

TEST_CASE_FIXTURE(Fixture, "explicit_self_overloaded_method_has_method_semantic_token")
{
    check(R"(
        type myClass = {
            foo: ((self: myClass) -> ()) & ((self: myClass, myArg: boolean) -> ()),
        }
        local a: myClass = nil
        a:foo()
    )");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    REQUIRE(!tokens.empty());

    auto token = getSemanticToken(tokens, Luau::Position{5, 10});
    REQUIRE(token);
    CHECK_EQ(token->tokenType, lsp::SemanticTokenTypes::Method);
    CHECK_EQ(token->tokenModifiers, lsp::SemanticTokenModifiers::None);
}

TEST_CASE_FIXTURE(Fixture, "references_of_self_within_a_method_have_semantic_tokens")
{
    check(R"(
        local T = {}
        function T:foo()
            self.value = true
        end
    )");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    REQUIRE(!tokens.empty());

    auto token = getSemanticToken(tokens, Luau::Position{3, 12});
    REQUIRE(token);
    CHECK_EQ(token->tokenType, lsp::SemanticTokenTypes::SelfKeyword);
    CHECK_EQ(token->tokenModifiers, lsp::SemanticTokenModifiers::None);
}

TEST_CASE_FIXTURE(Fixture, "references_of_explicitly_declared_self_in_a_non_method_function_definition_have_semantic_token")
{
    check(R"(
        local T = {}
        function T.foo(self: any)
            self.value = true
        end
    )");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    REQUIRE(!tokens.empty());

    auto parameter = getSemanticToken(tokens, Luau::Position{2, 23});
    REQUIRE(parameter);
    CHECK_EQ(parameter->tokenType, lsp::SemanticTokenTypes::SelfKeyword);
    CHECK_EQ(parameter->tokenModifiers, lsp::SemanticTokenModifiers::None);

    auto usage = getSemanticToken(tokens, Luau::Position{3, 12});
    REQUIRE(usage);
    CHECK_EQ(usage->tokenType, lsp::SemanticTokenTypes::SelfKeyword);
    CHECK_EQ(usage->tokenModifiers, lsp::SemanticTokenModifiers::None);
}

TEST_CASE_FIXTURE(Fixture, "explicitly_declared_self_parameter_does_not_have_semantic_token_modifier_in_method_function_definition")
{
    check(R"(
        local T = {}
        function T:foo(self: any)
        end
    )");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    REQUIRE(!tokens.empty());

    auto parameter = getSemanticToken(tokens, Luau::Position{2, 23});
    REQUIRE(parameter);
    CHECK_EQ(parameter->tokenType, lsp::SemanticTokenTypes::Parameter);
    CHECK_EQ(parameter->tokenModifiers, lsp::SemanticTokenModifiers::None);
}

TEST_CASE_FIXTURE(Fixture,
    "references_of_explicitly_declared_self_in_a_non_method_function_definition_does_not_have_semantic_token_if_self_was_not_first_parameter")
{
    check(R"(
        local T = {}
        function T.foo(input: any, self: any)
            self.value = true
        end
    )");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    REQUIRE(!tokens.empty());

    auto parameter = getSemanticToken(tokens, Luau::Position{2, 35});
    REQUIRE(parameter);
    CHECK_EQ(parameter->tokenType, lsp::SemanticTokenTypes::Parameter);
    CHECK_EQ(parameter->tokenModifiers, lsp::SemanticTokenModifiers::None);

    auto usage = getSemanticToken(tokens, Luau::Position{3, 12});
    REQUIRE(usage);
    CHECK_EQ(usage->tokenType, lsp::SemanticTokenTypes::Parameter);
    CHECK_EQ(usage->tokenModifiers, lsp::SemanticTokenModifiers::None);
}

TEST_CASE_FIXTURE(Fixture, "semantic_tokens_respects_cancellation")
{
    auto cancellationToken = std::make_shared<Luau::FrontendCancellationToken>();
    cancellationToken->cancel();
    
    auto document = newDocument("a.luau", "local x = 1");
    CHECK_THROWS_AS(workspace.semanticTokens(lsp::SemanticTokensParams{{{document}}}, cancellationToken), RequestCancelledException);
}

TEST_CASE_FIXTURE(Fixture, "array_sugar_type_does_not_produce_overlapping_synthetic_token")
{
    check(R"(
local x: { string } = {}
)");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    // The synthetic `number` index type introduced by `{ T }` desugaring must not produce
    // a semantic token, as it would overlap with the real `string` type reference token.
    auto synthetic = getSemanticToken(tokens, Luau::Position{1, 9});
    CHECK(!synthetic);

    auto real = getSemanticToken(tokens, Luau::Position{1, 11});
    REQUIRE(real);
    CHECK_EQ(real->tokenType, lsp::SemanticTokenTypes::Type);
}

TEST_CASE_FIXTURE(Fixture, "class_field_restating_a_primary_constructor_parameter_has_parameter_semantic_token")
{
    // A field that restates a primary constructor parameter is that parameter, so it reads as one;
    // a field the constructor knows nothing about stays an ordinary property.
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ENABLE_NEW_SOLVER();

    check(R"(
class Cat(name, actuallyaflerken)
    public name
    public age = 0
    private actuallyaflerken: number
end
)");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    auto restated = getSemanticToken(tokens, Luau::Position{2, 11});
    REQUIRE(restated);
    CHECK_EQ(restated->tokenType, lsp::SemanticTokenTypes::Parameter);

    auto annotated = getSemanticToken(tokens, Luau::Position{4, 12});
    REQUIRE(annotated);
    CHECK_EQ(annotated->tokenType, lsp::SemanticTokenTypes::Parameter);

    // `age` is not a parameter of the constructor, so it must not be coloured as one
    auto ownField = getSemanticToken(tokens, Luau::Position{3, 11});
    CHECK((!ownField || ownField->tokenType != lsp::SemanticTokenTypes::Parameter));
}

TEST_CASE_FIXTURE(Fixture, "class_and_trait_declarations_colour_their_names")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    check(R"(
trait Entry
    expect public name: string
end
export class File(public name: string) implements Entry end
)");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    auto trait = getSemanticToken(tokens, Luau::Position{1, 6});
    REQUIRE(trait);
    CHECK_EQ(trait->tokenType, lsp::SemanticTokenTypes::Interface);
    CHECK_EQ(trait->tokenModifiers, lsp::SemanticTokenModifiers::Declaration);

    auto klass = getSemanticToken(tokens, Luau::Position{4, 13});
    REQUIRE(klass);
    CHECK_EQ(klass->tokenType, lsp::SemanticTokenTypes::Class);
    CHECK_EQ(klass->tokenModifiers, lsp::SemanticTokenModifiers::Declaration);
}

TEST_CASE_FIXTURE(Fixture, "declared_class_colours_its_name_once_and_not_its_keyword")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuDeclareStatements{FFlag::LuwuDeclareStatements, true};
    ENABLE_NEW_SOLVER();

    check(R"(
declare class Semver(public const major: number)
end
)");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    // the global the parser adds for the class, `declare Semver: class<Semver>`, is located on the header
    CHECK_FALSE(getSemanticToken(tokens, Luau::Position{1, 8}));

    size_t nameTokens = 0;
    for (const auto& token : tokens)
        if (token.start == Luau::Position{1, 14})
            ++nameTokens;
    CHECK_EQ(nameTokens, 1);

    auto name = getSemanticToken(tokens, Luau::Position{1, 14});
    REQUIRE(name);
    CHECK_EQ(name->tokenType, lsp::SemanticTokenTypes::Class);
    CHECK_EQ(name->tokenModifiers, lsp::SemanticTokenModifiers::Declaration);
}

TEST_CASE_FIXTURE(Fixture, "object_typed_as_a_trait_is_not_coloured_as_the_trait")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ENABLE_NEW_SOLVER();

    check(R"(
trait Entry
    expect public name: string
end
class File(public name: string) implements Entry end
local function entry(): Entry
    return File("main.luau")
end
local ent = entry()
print(ent, Entry)
)");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    // A plain variable gets no token of its own (the grammar colours it), and certainly not the trait's
    auto object = getSemanticToken(tokens, Luau::Position{9, 6});
    CHECK((!object || object->tokenType != lsp::SemanticTokenTypes::Interface));

    auto trait = getSemanticToken(tokens, Luau::Position{9, 11});
    REQUIRE(trait);
    CHECK_EQ(trait->tokenType, lsp::SemanticTokenTypes::Interface);
}

TEST_CASE_FIXTURE(Fixture, "none_is_left_to_the_luwu_grammar")
{
    check("local x = none");

    // The Luau grammar doesn't know `none`, so in a Luau file the token is what marks it as a builtin
    auto luauTokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    auto luauToken = getSemanticToken(luauTokens, Luau::Position{0, 10});
    REQUIRE(luauToken);
    CHECK_EQ(luauToken->tokenModifiers, lsp::SemanticTokenModifiers::DefaultLibrary | lsp::SemanticTokenModifiers::Readonly);

    auto luwuTokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule(), /* grammarHighlightsNone= */ true);
    CHECK_FALSE(getSemanticToken(luwuTokens, Luau::Position{0, 10}));
}

// The position of the `occurrence`th (0-based) `word` on `line` of `source`
static Luau::Position wordPosition(const std::string& source, unsigned int line, const std::string& word, size_t occurrence = 0)
{
    size_t lineStart = 0;
    for (unsigned int i = 0; i < line; i++)
        lineStart = source.find('\n', lineStart) + 1;
    std::string text = source.substr(lineStart, source.find('\n', lineStart) - lineStart);

    size_t column = text.find(word);
    for (size_t i = 0; i < occurrence; i++)
        column = text.find(word, column + 1);
    REQUIRE(column != std::string::npos);
    return Luau::Position{line, static_cast<unsigned int>(column)};
}

static void checkKeywordToken(const std::vector<SemanticToken>& tokens, const Luau::Position& position)
{
    auto token = getSemanticToken(tokens, position);
    REQUIRE(token);
    CHECK_EQ(token->tokenType, lsp::SemanticTokenTypes::Keyword);
}

static void checkNotKeywordToken(const std::vector<SemanticToken>& tokens, const Luau::Position& position)
{
    auto token = getSemanticToken(tokens, position);
    if (token)
        CHECK_NE(token->tokenType, lsp::SemanticTokenTypes::Keyword);
}

TEST_CASE_FIXTURE(Fixture, "table_comprehension_when_and_give_have_keyword_semantic_tokens")
{
    ScopedFastFlag luwuIfLocal{FFlag::LuwuIfLocal, true};
    ScopedFastFlag luwuTableComprehensions{FFlag::LuwuTableComprehensions, true};
    ENABLE_NEW_SOLVER();

    // `when` and `give` ending their lines are what the grammar can't tell apart from names
    std::string source = "local xs = { 1, 2 }\n"
                         "local ys = { for _, v in xs when\n"
                         "    v > 1 give\n"
                         "    v * 2 }\n"
                         "local zs = { for _, v in xs when const w = v when w > 1 give w }\n"
                         "local ns = { for i = 1, 10 give i }\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    checkKeywordToken(tokens, wordPosition(source, 1, "when"));
    checkKeywordToken(tokens, wordPosition(source, 2, "give"));
    checkKeywordToken(tokens, wordPosition(source, 4, "when", 0));
    checkKeywordToken(tokens, wordPosition(source, 4, "when", 1));
    checkKeywordToken(tokens, wordPosition(source, 4, "give"));
    checkKeywordToken(tokens, wordPosition(source, 5, "give"));
}

TEST_CASE_FIXTURE(Fixture, "if_local_when_has_keyword_semantic_token")
{
    ScopedFastFlag luwuIfLocal{FFlag::LuwuIfLocal, true};
    ENABLE_NEW_SOLVER();

    std::string source = "local function f(s: string?)\n"
                         "    if local n = s when\n"
                         "        #n > 0 then\n"
                         "    end\n"
                         "    local y = if local m = s when #m > 0 then m else nil\n"
                         "end\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    checkKeywordToken(tokens, wordPosition(source, 1, "when"));
    checkKeywordToken(tokens, wordPosition(source, 4, "when"));
}

TEST_CASE_FIXTURE(Fixture, "do_expression_give_has_keyword_semantic_token")
{
    ScopedFastFlag doExpr{FFlag::LuwuDoExpr, true};
    ENABLE_NEW_SOLVER();

    std::string source = "local a = do\n"
                         "    give\n"
                         "        5\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    checkKeywordToken(tokens, wordPosition(source, 1, "give"));
}

TEST_CASE_FIXTURE(Fixture, "type_destructure_colors_only_the_type_names")
{
    ScopedFastFlag luwuDestructuring{FFlag::LuwuDestructuring, true};
    ENABLE_NEW_SOLVER();

    // `type .{Content} = chimera` desugars to `type Content = chimera.Content`, a reference whose prefix is written
    // after its name: `Content` is coloured as a type, and nothing lands on `chimera`
    std::string source = "local chimera = {}\n"
                         "type .{ Content } = chimera\n"
                         "local x: chimera.Content\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    auto content = getSemanticToken(tokens, wordPosition(source, 1, "Content"));
    REQUIRE(content);
    CHECK_EQ(content->end.column - content->start.column, 7);

    auto module = wordPosition(source, 1, "chimera");
    for (const auto& token : tokens)
        if (token.start.line == 1)
            CHECK(token.end.column <= module.column);

    // a written `chimera.Content` still colours both parts, by their own locations
    auto prefix = getSemanticToken(tokens, wordPosition(source, 2, "chimera"));
    REQUIRE(prefix);
    CHECK_EQ(prefix->tokenType, lsp::SemanticTokenTypes::Namespace);
    CHECK_EQ(prefix->end.column - prefix->start.column, 7);
    auto name = getSemanticToken(tokens, wordPosition(source, 2, "Content"));
    REQUIRE(name);
    CHECK_EQ(name->end.column - name->start.column, 7);
}

TEST_CASE_FIXTURE(Fixture, "destructured_names_get_one_token_each_and_the_pattern_none")
{
    ScopedFastFlag luwuDestructuring{FFlag::LuwuDestructuring, true};
    ENABLE_NEW_SOLVER();

    // The hidden local an unnamed pattern binds its value to spans the whole `.{...}`, and each field's desugared
    // read sits on its key: neither is source anyone wrote
    std::string source = "local t = { h1 = function() end, h2 = function() end }\n"
                         "local function f() end\n"
                         "const .{ h1, h2 } = t\n"
                         "const .{ x } = f\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    for (unsigned int line : {2u, 3u})
        CHECK_FALSE(getSemanticToken(tokens, wordPosition(source, line, ".{")));

    for (const char* name : {"h1", "h2"})
    {
        auto position = wordPosition(source, 2, name);
        size_t count = std::count_if(tokens.begin(), tokens.end(),
            [&](const SemanticToken& token)
            {
                return token.start == position;
            });
        CHECK_EQ(count, 1);
        auto token = getSemanticToken(tokens, position);
        REQUIRE(token);
        CHECK_EQ(token->tokenType, lsp::SemanticTokenTypes::Function);
    }
}

TEST_CASE_FIXTURE(Fixture, "destructured_keys_read_under_another_name_are_properties")
{
    ScopedFastFlag luwuDestructuring{FFlag::LuwuDestructuring, true};
    ENABLE_NEW_SOLVER();

    std::string source = "local t = { h1 = 1, h2 = 2, sub = { gz = 1 } }\n"
                         "const .{ h1 as H1, h2, sub as .{ gz as Gz } } = t\n"
                         "for _, p.{ h1 as a } in { t } do end\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    for (const char* key : {"h1", "sub", "gz"})
    {
        auto token = getSemanticToken(tokens, wordPosition(source, 1, key));
        REQUIRE(token);
        CHECK_EQ(token->tokenType, lsp::SemanticTokenTypes::Property);
    }
    auto loopKey = getSemanticToken(tokens, wordPosition(source, 2, "h1"));
    REQUIRE(loopKey);
    CHECK_EQ(loopKey->tokenType, lsp::SemanticTokenTypes::Property);

    // The names that get bound aren't properties
    for (const char* name : {"H1", "h2", "Gz"})
    {
        auto token = getSemanticToken(tokens, wordPosition(source, 1, name));
        CHECK((!token || token->tokenType != lsp::SemanticTokenTypes::Property));
    }
}

TEST_CASE_FIXTURE(Fixture, "variables_named_give_and_when_are_not_keywords")
{
    ScopedFastFlag luwuIfLocal{FFlag::LuwuIfLocal, true};
    ScopedFastFlag luwuTableComprehensions{FFlag::LuwuTableComprehensions, true};
    ScopedFastFlag doExpr{FFlag::LuwuDoExpr, true};
    ENABLE_NEW_SOLVER();

    std::string source = "local give = 1\n"
                         "local when = give\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    checkNotKeywordToken(tokens, wordPosition(source, 0, "give"));
    checkNotKeywordToken(tokens, wordPosition(source, 1, "when"));
    checkNotKeywordToken(tokens, wordPosition(source, 1, "give"));
}

TEST_CASE_FIXTURE(Fixture, "type_test_is_not_coloured_as_the_call_it_parses_to")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag matchExpressions{FFlag::DebugLuwuMatchExpressions, true};
    ENABLE_NEW_SOLVER();

    // `p is Point` is parsed as `class.isinstance(p, Point)` and `p is string` as `type(p) == "string"`. Their callees
    // are located on the whole test.
    std::string source = "class Point(public x: number) end\n"
                         "local p: unknown = Point(1)\n"
                         "local a = p is Point\n"
                         "local b = p is string\n";
    auto uri = newDocument("main.luwu", source);
    auto moduleName = workspace.fileResolver.getModuleName(uri);
    workspace.frontend.check(moduleName);

    auto tokens = getSemanticTokens(workspace.frontend, getModule(moduleName), workspace.frontend.getSourceModule(moduleName));

    CHECK_FALSE(getSemanticToken(tokens, wordPosition(source, 2, "p")));
    CHECK_FALSE(getSemanticToken(tokens, wordPosition(source, 3, "p")));

    auto point = getSemanticToken(tokens, wordPosition(source, 2, "Point"));
    REQUIRE(point);
    CHECK_EQ(point->tokenType, lsp::SemanticTokenTypes::Class);
}

TEST_CASE_FIXTURE(Fixture, "type_test_pattern_colours_only_the_tested_name")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag matchExpressions{FFlag::DebugLuwuMatchExpressions, true};
    ENABLE_NEW_SOLVER();

    // The test of `node is Add {left, right}` reads `node` from a made-up local read located on the whole test
    std::string source = "class Add(public left: number, public right: number) end\n"
                         "local function eval(node: unknown): number\n"
                         "    if node is Add {left, right} then\n"
                         "        return left + right\n"
                         "    end\n"
                         "    return 0\n"
                         "end\n";
    auto uri = newDocument("main.luwu", source);
    auto moduleName = workspace.fileResolver.getModuleName(uri);
    workspace.frontend.check(moduleName);

    auto tokens = getSemanticTokens(workspace.frontend, getModule(moduleName), workspace.frontend.getSourceModule(moduleName),
        /* grammarHighlightsNone= */ true, workspace.fileResolver.getTextDocument(uri));

    auto node = getSemanticToken(tokens, wordPosition(source, 2, "node"));
    REQUIRE(node);
    CHECK_EQ(node->tokenType, lsp::SemanticTokenTypes::Parameter);
    CHECK_EQ(node->end.column, wordPosition(source, 2, " is").column);

    CHECK_FALSE(getSemanticToken(tokens, wordPosition(source, 2, "is")));

    auto add = getSemanticToken(tokens, wordPosition(source, 2, "Add"));
    REQUIRE(add);
    CHECK_EQ(add->tokenType, lsp::SemanticTokenTypes::Class);
}

TEST_CASE_FIXTURE(Fixture, "moonwave_tags_at_the_start_of_doc_lines")
{
    auto source = R"(
        --- Adds things
        --- @param count how many
        --- reads @std/fs, which isn't a tag
        -- @param not a doc comment
        local function add(count: number) end
    )";

    auto uri = newDocument("foo.luau", source);
    auto moduleName = workspace.fileResolver.getModuleName(uri);
    workspace.checkStrict(moduleName, nullptr);

    std::vector<SemanticToken> tokens;
    addMoonwaveTagTokens(tokens, workspace.frontend.getSourceModule(moduleName), workspace.fileResolver.getTextDocument(uri));

    REQUIRE_EQ(tokens.size(), 2);
    CHECK_EQ(tokens[0].start.line, 2);
    CHECK_EQ(tokens[0].start.column, 12);
    CHECK_EQ(tokens[0].end.column, 18);
    CHECK_EQ(tokens[0].tokenType, lsp::SemanticTokenTypes::Decorator);
    CHECK_EQ(tokens[1].start.column, 19);
    CHECK_EQ(tokens[1].tokenType, lsp::SemanticTokenTypes::Parameter);
}

TEST_CASE_FIXTURE(Fixture, "doc_reference_code_is_highlighted_like_code")
{
    ScopedFastFlag inLuwuDocs{FFlag::LuwuInLuwuDocs, true};

    std::string source = "local lib = { go = function() end, count = 1 }\n"
                         "type Options = { x: number }\n"
                         "--- uses [lib.go] and [lib.count], see [type Options] and [Options]\n"
                         "--- [fmt = lib]\n"
                         "--- then [fmt.go] and [string.split], [@std/str] and [a link]\n"
                         "---\n"
                         "--- [a link]: https://example.com\n"
                         "local function f(n: number) end\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    auto expect = [&](Luau::Position position, lsp::SemanticTokenTypes type)
    {
        auto token = getSemanticToken(tokens, position);
        REQUIRE_MESSAGE(token, "no token at " << position.line << ":" << position.column);
        CHECK_MESSAGE(token->tokenType == type, "at " << position.line << ":" << position.column << ": " << int(token->tokenType));
    };

    expect(wordPosition(source, 2, "lib"), lsp::SemanticTokenTypes::Variable);
    expect(wordPosition(source, 2, "go"), lsp::SemanticTokenTypes::Function);
    expect(wordPosition(source, 2, "count"), lsp::SemanticTokenTypes::Property);
    expect(wordPosition(source, 2, "type"), lsp::SemanticTokenTypes::Keyword);
    expect(wordPosition(source, 2, "Options"), lsp::SemanticTokenTypes::Type);
    expect(wordPosition(source, 2, "Options", 1), lsp::SemanticTokenTypes::Type);
    expect(wordPosition(source, 3, "fmt"), lsp::SemanticTokenTypes::Variable);
    expect(wordPosition(source, 3, "lib"), lsp::SemanticTokenTypes::Variable);
    // through the binding
    expect(wordPosition(source, 4, "go"), lsp::SemanticTokenTypes::Function);
    expect(wordPosition(source, 4, "string"), lsp::SemanticTokenTypes::Variable);
    // the string library's functions take a `self`, so `string.split` is a method in code too
    expect(wordPosition(source, 4, "split"), lsp::SemanticTokenTypes::Method);
    expect(wordPosition(source, 4, "@std/str"), lsp::SemanticTokenTypes::String);

    // the brackets and dots are punctuation, and all of it is marked as code in documentation
    expect(wordPosition(source, 2, "[lib"), lsp::SemanticTokenTypes::Punctuation);
    expect(wordPosition(source, 2, ".go"), lsp::SemanticTokenTypes::Punctuation);
    expect(wordPosition(source, 2, "] and"), lsp::SemanticTokenTypes::Punctuation);
    expect(wordPosition(source, 3, " = "), lsp::SemanticTokenTypes::Punctuation);
    auto go = getSemanticToken(tokens, wordPosition(source, 2, "go"));
    REQUIRE(go);
    CHECK_EQ(go->tokenModifiers, lsp::SemanticTokenModifiers::Documentation);

    // a markdown link is prose
    CHECK_FALSE(getSemanticToken(tokens, wordPosition(source, 4, "a link")));
    CHECK_FALSE(getSemanticToken(tokens, wordPosition(source, 2, "uses")));
}

TEST_CASE_FIXTURE(Fixture, "bundle_made_up_callee_is_not_coloured")
{
    ScopedFastFlag bundles{FFlag::DebugLuwuBundles, true};

    // `.(1, 2)` is parsed as `bundle.pack(1, 2)` with the callee on the `.`
    check("local pair = .(1, 2)\n");

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());
    CHECK_FALSE(getSemanticToken(tokens, Luau::Position{0, 13}));
}

TEST_CASE_FIXTURE(Fixture, "self_and_Self_in_classes_and_traits_are_self_keywords")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag luwuTraits{FFlag::LuwuTraits, true};
    ScopedFastFlag luwuGenericNominals{FFlag::LuwuGenericNominals, true};
    ENABLE_NEW_SOLVER();

    std::string source = "class Box<T>(public inner: T)\n"
                         "    function is_empty(self: Box<T>): boolean\n"
                         "        return self.inner == nil\n"
                         "    end\n"
                         "    function copy(self): Self\n"
                         "        return Self(self.inner)\n"
                         "    end\n"
                         "end\n";
    auto uri = newDocument("main.luwu", source);
    auto moduleName = workspace.fileResolver.getModuleName(uri);
    workspace.frontend.check(moduleName);

    auto tokens = getSemanticTokens(workspace.frontend, getModule(moduleName), workspace.frontend.getSourceModule(moduleName));

    auto expectSelf = [&](unsigned int line, const std::string& word, size_t occurrence = 0)
    {
        auto token = getSemanticToken(tokens, wordPosition(source, line, word, occurrence));
        REQUIRE_MESSAGE(token, word);
        CHECK_EQ(token->tokenType, lsp::SemanticTokenTypes::SelfKeyword);
        CHECK_EQ(token->tokenModifiers, lsp::SemanticTokenModifiers::None);
    };
    expectSelf(1, "self");
    expectSelf(2, "self");
    expectSelf(4, "self");
    expectSelf(4, "Self");
    expectSelf(5, "Self");
    expectSelf(5, "self");
}

TEST_CASE_FIXTURE(Fixture, "match_arm_binding_does_not_colour_the_subject_over_it")
{
    ScopedFastFlag luwuClasses{FFlag::LuwuClasses, true};
    ScopedFastFlag matchExpressions{FFlag::DebugLuwuMatchExpressions, true};
    ENABLE_NEW_SOLVER();

    // `case found is Found` reads the subject `outcome` on `found` (binding it) and on `is` (testing it)
    std::string source = "class Found(public x: number) end\n"
                         "class LookupFailed(public y: number) end\n"
                         "local function note(outcome: Found | LookupFailed): string\n"
                         "    return match outcome\n"
                         "        case found is Found then tostring(found)\n"
                         "        case failed is LookupFailed then tostring(failed)\n"
                         "        else \"x\"\n"
                         "end\n";
    auto uri = newDocument("main.luwu", source);
    auto moduleName = workspace.fileResolver.getModuleName(uri);
    workspace.frontend.check(moduleName);

    auto tokens = getSemanticTokens(workspace.frontend, getModule(moduleName), workspace.frontend.getSourceModule(moduleName),
        /* grammarHighlightsNone= */ true, workspace.fileResolver.getTextDocument(uri));

    for (unsigned int line : {4u, 5u})
    {
        for (const auto& token : tokens)
            CHECK_MESSAGE(!(token.start.line == line && token.tokenType == lsp::SemanticTokenTypes::Parameter), "line ", line);
    }

    auto found = getSemanticToken(tokens, wordPosition(source, 4, "Found"));
    REQUIRE(found);
    CHECK_EQ(found->tokenType, lsp::SemanticTokenTypes::Class);

    auto lookupFailed = getSemanticToken(tokens, wordPosition(source, 5, "LookupFailed"));
    REQUIRE(lookupFailed);
    CHECK_EQ(lookupFailed->tokenType, lsp::SemanticTokenTypes::Class);
}

TEST_CASE_FIXTURE(Fixture, "names_destructured_from_a_required_module_in_a_do_expression_are_functions")
{
    ScopedFastFlag luwuDestructuring{FFlag::LuwuDestructuring, true};
    ScopedFastFlag luwuDoExpr{FFlag::LuwuDoExpr, true};
    ENABLE_NEW_SOLVER();

    auto lib = "return { readfile = function(path: string): string return path end, sub = {} }\n";
    tempDir.write_child("lib.luau", lib);
    newDocument("lib.luau", lib);

    std::string source = "const fs = do\n"
                         "    const .{ readfile, sub } = require(\"./lib\")\n"
                         "    give .{ readfile, sub }\n"
                         "end\n"
                         "const .{ readfile } = require(\"./lib\")\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    for (unsigned int line : {1u, 4u})
    {
        auto token = getSemanticToken(tokens, wordPosition(source, line, "readfile"));
        REQUIRE(token);
        CHECK_EQ(token->tokenType, lsp::SemanticTokenTypes::Function);
    }
}

TEST_CASE_FIXTURE(Fixture, "restructured_fields_are_coloured_by_their_values")
{
    ScopedFastFlag luwuDestructuring{FFlag::LuwuDestructuring, true};
    ENABLE_NEW_SOLVER();

    std::string source = "local function bytes() end\n"
                         "local count = 1\n"
                         "local t = .{ bytes, count }\n";
    check(source);

    auto tokens = getSemanticTokens(workspace.frontend, getMainModule(), getMainSourceModule());

    // The key and the value share their location, and only one token may start there
    for (const char* name : {"bytes", "count"})
    {
        auto position = wordPosition(source, 2, name);
        size_t count = std::count_if(tokens.begin(), tokens.end(),
            [&](const SemanticToken& token)
            {
                return token.start == position;
            });
        CHECK_LE(count, 1);
    }

    auto function = getSemanticToken(tokens, wordPosition(source, 2, "bytes"));
    REQUIRE(function);
    CHECK_EQ(function->tokenType, lsp::SemanticTokenTypes::Function);
}

TEST_SUITE_END();
