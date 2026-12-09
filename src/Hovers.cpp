#include "LSP/Hovers.hpp"
#include "LSP/EmbeddedResources.hpp"

#include <unordered_map>

#include "nlohmann/json.hpp"

using json = nlohmann::json;

namespace
{

const std::unordered_map<std::string, std::string>& keywordHoverDatabase()
{
    static const std::unordered_map<std::string, std::string> database = []
    {
        std::unordered_map<std::string, std::string> result;

        json data = json::parse(embedded::hovers(), /* cb= */ nullptr, /* allow_exceptions= */ false);
        if (data.is_object())
            for (const auto& [keyword, docs] : data.items())
                if (docs.is_string())
                    result[keyword] = docs.get<std::string>();

        return result;
    }();

    return database;
}

} // namespace

std::optional<std::string> getKeywordHoverDocs(const std::string& keyword)
{
    auto& database = keywordHoverDatabase();
    if (auto it = database.find(keyword); it != database.end())
        return it->second;
    return std::nullopt;
}

std::optional<KeywordHoverMatch> findTableAccessKeywordAtPosition(Luau::AstNode* node, Luau::Position position)
{
    auto table = node ? node->as<Luau::AstTypeTable>() : nullptr;
    if (!table)
        return std::nullopt;

    auto access = [&](Luau::AstTableAccess access, const std::optional<Luau::Location>& location) -> std::optional<KeywordHoverMatch>
    {
        if (!location || !location->containsClosed(position) || access == Luau::AstTableAccess::ReadWrite)
            return std::nullopt;
        return KeywordHoverMatch{access == Luau::AstTableAccess::Read ? "read" : "write", *location};
    };

    for (const auto& prop : table->props)
        if (auto found = access(prop.access, prop.accessLocation))
            return found;
    if (table->indexer)
        return access(table->indexer->access, table->indexer->accessLocation);
    return std::nullopt;
}

std::optional<KeywordHoverMatch> findKeywordDocKeyAtPosition(const std::vector<Luau::AstNode*>& ancestry, Luau::Position position)
{
    if (ancestry.empty())
        return std::nullopt;

    auto contains = [position](const Luau::Location& location)
    {
        return location.containsClosed(position);
    };
    auto match = [](std::string key, const Luau::Location& range) -> std::optional<KeywordHoverMatch>
    {
        return KeywordHoverMatch{std::move(key), range};
    };

    // A function statement's `functionLocation`/`keywordLocation` (and a class member's
    // qualifier/keyword locations) can never be reached through `node` alone: the AstExprFunction
    // body's own location spans the *entire* `function ... end` (matching or nearly matching its
    // wrapping AstStatFunction/AstStatLocalFunction's location), so findNodeOrTypeAtPosition always
    // prefers that inner, narrower-or-equal AstExprFunction over the wrapping statement -- and class
    // member qualifiers are on plain AstClassProperty/AstClassMethod structs that the AstVisitor
    // traversal never selects directly at all. So check both explicitly against `ancestry` (which,
    // unlike `node`, includes every enclosing node, not just the innermost match) before falling
    // back to the generic node-based checks below.
    // Luwu Traits (rfcs/classes/traits.md): a member's `scoped`, its `static`, `shared` or `own`, and the `inherit` of an
    // `inherit(...)` pattern and each word in it
    auto placementKeyword = [&](const Luau::AstClassMemberPlacement placement,
                                const std::optional<Luau::Location>& placementLocation,
                                const Luau::AstClassInheritPattern* pattern,
                                const std::optional<Luau::Location>& scopedLocation) -> std::optional<KeywordHoverMatch>
    {
        if (scopedLocation && contains(*scopedLocation))
            return match("scoped", *scopedLocation);

        if (pattern)
        {
            constexpr unsigned inheritKeywordLength = 7;
            const Luau::Position begin = pattern->location.begin;
            const Luau::Location keyword{begin, Luau::Position{begin.line, begin.column + inheritKeywordLength}};
            if (contains(keyword))
                return match("inherit", keyword);

            for (const Luau::AstClassInheritWordAt& word : pattern->words)
            {
                if (contains(word.location))
                    return match(std::string("inherit_") + Luau::toString(word.word), word.location);
            }
            return std::nullopt;
        }

        const char* keyword = Luau::toString(placement);
        if (keyword && placementLocation && contains(*placementLocation))
            return match(keyword, *placementLocation);
        return std::nullopt;
    };

    for (auto it = ancestry.rbegin(); it != ancestry.rend(); ++it)
    {
        // Luwu Declare Statements: a declared class's members and constructor are on its shape
        Luau::AstStatClass* classStat = (*it)->as<Luau::AstStatClass>();
        if (auto declaredClass = (*it)->as<Luau::AstStatDeclareClass>())
            classStat = declaredClass->shape;

        if (classStat)
        {
            // Luwu Traits (rfcs/classes/traits.md): the `implements` and `needs` lists
            if (classStat->implementsLocation && contains(*classStat->implementsLocation))
                return match("implements", *classStat->implementsLocation);
            if (classStat->needsLocation && contains(*classStat->needsLocation))
                return match("needs", *classStat->needsLocation);

            if (const auto* ctor = classStat->primaryConstructor)
            {
                // An access specifier written between the class's name and its primary
                // constructor's parameter list -- `class Particle private (...)` -- qualifies the
                // *constructor*, not the class and not any one field, so it gets its own doc
                // rather than reusing the plain `public`/`private` one, which would describe the
                // wrong thing entirely at this position.
                if (ctor->qualifierLocation && contains(*ctor->qualifierLocation))
                    return match(
                        ctor->visibility == Luau::AstClassMemberVisibility::Private ? "primary_constructor_private"
                                                                                    : "primary_constructor_public",
                        *ctor->qualifierLocation
                    );

                // Each parameter implicitly declares a field of the same name, so a specifier or
                // `const` written on a parameter describes that implicit field -- again close to,
                // but not the same as, what those keywords mean on a class body member.
                for (const auto& qualifiers : ctor->argsQualifiers)
                {
                    if (qualifiers.qualifierLocation && contains(*qualifiers.qualifierLocation))
                        return match(
                            qualifiers.visibility == Luau::AstClassMemberVisibility::Private ? "primary_constructor_param_private"
                                                                                             : "primary_constructor_param_public",
                            *qualifiers.qualifierLocation
                        );
                    if (qualifiers.constLocation && contains(*qualifiers.constLocation))
                        return match("primary_constructor_param_const", *qualifiers.constLocation);
                }
            }

            for (const auto& member : classStat->members)
            {
                if (auto prop = member.get_if<Luau::AstClassProperty>())
                {
                    if (prop->expectLocation && contains(*prop->expectLocation))
                        return match("expect", *prop->expectLocation);
                    if (prop->qualifierLocation && contains(*prop->qualifierLocation))
                        return match(
                            prop->visibility == Luau::AstClassMemberVisibility::Private ? "private" : "public", *prop->qualifierLocation
                        );
                    // A class field's `const` means "immutable after construction", not "can't be
                    // reassigned in this scope" -- worth its own doc, distinct from a local `const`.
                    if (prop->constLocation && contains(*prop->constLocation))
                        return match("class_const", *prop->constLocation);
                    if (prop->finalLocation && contains(*prop->finalLocation))
                        return match("final", *prop->finalLocation);
                    if (auto keyword = placementKeyword(prop->placement, prop->placementLocation, prop->inheritPattern, prop->scopedLocation))
                        return keyword;
                }
                else if (auto method = member.get_if<Luau::AstClassMethod>())
                {
                    if (method->qualifierLocation && contains(*method->qualifierLocation))
                        return match(
                            method->visibility == Luau::AstClassMemberVisibility::Private ? "private" : "public", *method->qualifierLocation
                        );
                    if (method->expectLocation && contains(*method->expectLocation))
                        return match("expect", *method->expectLocation);
                    if (method->finalLocation && contains(*method->finalLocation))
                        return match("final", *method->finalLocation);
                    if (auto keyword = placementKeyword(method->placement, method->placementLocation, method->inheritPattern, method->scopedLocation))
                        return keyword;
                    if (contains(method->keywordLocation))
                        return match("function", method->keywordLocation);
                }
            }
        }
        else if (auto stat = (*it)->as<Luau::AstStatFunction>())
        {
            if (contains(stat->functionLocation))
                return match("function", stat->functionLocation);
        }
        else if (auto stat = (*it)->as<Luau::AstStatLocalFunction>())
        {
            // `const function f() ... end` is worth documenting as its own thing, distinct from a
            // plain `local function` or a local `const` -- it reads like neither on its own, and
            // the highlight should cover both keywords together, not just whichever one of the two
            // the cursor happened to land on.
            Luau::Location combined(stat->keywordLocation.begin, stat->functionLocation.end);
            if (contains(stat->keywordLocation))
                return stat->isConst ? match("const_function", combined) : match("local", stat->keywordLocation);
            if (contains(stat->functionLocation))
                return stat->isConst ? match("const_function", combined) : match("function", stat->functionLocation);
        }
    }

    Luau::AstNode* node = ancestry.back();

    // Luwu If Local: the `when` between a condition's clauses
    auto whenIn = [&](const Luau::AstArray<Luau::AstIfClause>& clauses) -> std::optional<Luau::Location>
    {
        for (const Luau::AstIfClause& clause : clauses)
        {
            if (clause.whenLocation && contains(*clause.whenLocation))
                return clause.whenLocation;
        }
        return std::nullopt;
    };

    // Luwu Pattern Matching: `match` (absent in `try e case ...`, whose subject starts where the `match` does) and its arms'
    // `case`, `when`, `then` and `else`
    auto matchKeyword = [&](const Luau::Location& location,
                            const Luau::AstMatchSubject& subject,
                            const Luau::AstArray<Luau::AstMatchArm>& arms,
                            const char* doc) -> std::optional<KeywordHoverMatch>
    {
        constexpr unsigned matchKeywordLength = 5;
        Luau::Location keyword{location.begin, Luau::Position{location.begin.line, location.begin.column + matchKeywordLength}};
        bool hasKeyword = subject.value && subject.value->location.begin != location.begin;
        if (hasKeyword && contains(keyword))
            return match(doc, keyword);

        for (const Luau::AstMatchArm& arm : arms)
        {
            if (contains(arm.keywordLocation))
            {
                switch (arm.kind)
                {
                case Luau::AstMatchArm::Case:
                    return match("case", arm.keywordLocation);
                case Luau::AstMatchArm::When:
                    return match("match_when", arm.keywordLocation);
                case Luau::AstMatchArm::Else:
                    return match("match_else", arm.keywordLocation);
                }
            }
            if (arm.thenLocation && contains(*arm.thenLocation))
                return match("match_then", *arm.thenLocation);
            if (auto when = whenIn(arm.clauses))
                return match("when", *when);
        }

        return std::nullopt;
    };

    // Luwu Pattern Matching: a pattern's `is` or `implements`
    for (auto it = ancestry.rbegin(); it != ancestry.rend(); ++it)
    {
        auto pattern = (*it)->as<Luau::AstExprMatchPattern>();
        if (!pattern || !contains(pattern->keywordLocation))
            continue;
        if (pattern->implements)
            return match("implements_pattern", pattern->keywordLocation);
        return match(pattern->negated ? "is_not_pattern" : "is_pattern", pattern->keywordLocation);
    }

    // Luwu If Local: a `for` loop's or comprehension's `when` chain is an `if` whose `ifLocation` is the first `when`
    if (auto stat = node->as<Luau::AstStatIf>(); stat && stat->isWhenGuard)
    {
        if (contains(stat->ifLocation))
            return match("loop_when", stat->ifLocation);
        if (auto when = whenIn(stat->clauses))
            return match("loop_when", *when);
    }
    if (auto stat = node->as<Luau::AstStatWhile>(); stat && whenIn(stat->clauses))
        return match("while_when", *whenIn(stat->clauses));
    if (auto stat = node->as<Luau::AstStatIf>(); stat && whenIn(stat->clauses))
        return match("when", *whenIn(stat->clauses));
    if (auto expr = node->as<Luau::AstExprIfElse>(); expr && whenIn(expr->clauses))
        return match("when", *whenIn(expr->clauses));

    // Luwu Do Expressions: `do` starting a do expression (not the `x or return` shorthand), and `give`
    if (auto expr = node->as<Luau::AstExprDo>(); expr && !expr->shorthand)
    {
        Luau::Location doKeyword{expr->location.begin, Luau::Position{expr->location.begin.line, expr->location.begin.column + 2}};
        if (contains(doKeyword))
            return match("do_expr", doKeyword);
    }
    if (auto stat = node->as<Luau::AstStatGive>())
    {
        Luau::Location giveKeyword{stat->location.begin, Luau::Position{stat->location.begin.line, stat->location.begin.column + 4}};
        if (contains(giveKeyword))
            return match("give", giveKeyword);
    }

    // Luwu Push and Pop Operators: `<+`, and the `<-` a pop starts with
    if (auto stat = node->as<Luau::AstStatPush>(); stat && contains(stat->opLocation))
        return match("push_operator", stat->opLocation);
    if (auto expr = node->as<Luau::AstExprPop>())
    {
        Luau::Location popOperator{expr->location.begin, Luau::Position{expr->location.begin.line, expr->location.begin.column + 2}};
        if (contains(popOperator))
            return match("pop_operator", popOperator);
    }

    if (auto stat = node->as<Luau::AstStatIf>())
    {
        if (contains(stat->ifLocation))
            // The same field marks both a leading `if` and a chained `elseif` -- tell them apart
            // by token length ("if" is 2 chars, "elseif" is 6), since both get their own doc.
            return stat->ifLocation.end.column - stat->ifLocation.begin.column == 2 ? match("if", stat->ifLocation)
                                                                                     : match("elseif", stat->ifLocation);
        if (stat->thenLocation && contains(*stat->thenLocation))
            return match("then", *stat->thenLocation);
        if (stat->elseLocation && contains(*stat->elseLocation))
            return match("else", *stat->elseLocation);
    }
    else if (auto expr = node->as<Luau::AstExprIfElse>())
    {
        // Documented separately from the statement: an `if` expression evaluates to a value, takes
        // exactly one expression per branch, and has no `end`. An `elseif` clause parses into a
        // nested AstExprIfElse whose own `ifLocation` is the `elseif` token, so tell the two apart
        // by token length the same way the statement case does.
        if (contains(expr->ifLocation))
            return expr->ifLocation.end.column - expr->ifLocation.begin.column == 2 ? match("if_expr", expr->ifLocation)
                                                                                    : match("elseif", expr->ifLocation);
        if (expr->thenLocation && contains(*expr->thenLocation))
            return match("then", *expr->thenLocation);
        if (expr->elseLocation && contains(*expr->elseLocation))
            return match("else", *expr->elseLocation);
    }
    else if (auto expr = node->as<Luau::AstExprMatch>())
    {
        if (auto found = matchKeyword(expr->location, expr->subject, expr->arms, "match"))
            return found;
    }
    else if (auto stat = node->as<Luau::AstStatMatch>())
    {
        if (auto found = matchKeyword(stat->location, stat->subject, stat->arms, "match_stat"))
            return found;
    }
    else if (auto stat = node->as<Luau::AstStatWhile>())
    {
        if (contains(stat->whileLocation))
            return match("while", stat->whileLocation);
        if (stat->hasDo && contains(stat->doLocation))
            return match("do", stat->doLocation);
    }
    else if (auto stat = node->as<Luau::AstStatRepeat>())
    {
        if (contains(stat->repeatLocation))
            return match("repeat", stat->repeatLocation);
        if (contains(stat->untilLocation))
            return match("until", stat->untilLocation);
    }
    else if (auto stat = node->as<Luau::AstStatFor>())
    {
        if (contains(stat->forLocation))
            return match("for", stat->forLocation);
        if (stat->hasDo && contains(stat->doLocation))
            return match("do", stat->doLocation);
    }
    else if (auto stat = node->as<Luau::AstStatForIn>())
    {
        if (contains(stat->forLocation))
            return match("for", stat->forLocation);
        if (stat->hasIn && contains(stat->inLocation))
            return match("in", stat->inLocation);
        if (stat->hasDo && contains(stat->doLocation))
            return match("do", stat->doLocation);
    }
    else if (auto stat = node->as<Luau::AstStatReturn>())
    {
        if (contains(stat->returnLocation))
            return match("return", stat->returnLocation);
    }
    else if (node->is<Luau::AstStatBreak>())
    {
        return match("break", node->location);
    }
    else if (node->is<Luau::AstStatContinue>())
    {
        return match("continue", node->location);
    }
    else if (auto stat = node->as<Luau::AstStatLocal>())
    {
        if (stat->keywordLocation && contains(*stat->keywordLocation))
            return stat->isConst ? match("const", *stat->keywordLocation) : match("local", *stat->keywordLocation);
    }
    else if (auto stat = node->as<Luau::AstStatTypeAlias>())
    {
        if (stat->exported)
        {
            // Same trick as AstStatClass below: `exported` guarantees stat->location begins with
            // the literal 6-character `export` token (see luwu Parser.cpp's ident=="export"
            // handling), and there's no AstStatTypeAlias::exportLocation field to read instead.
            Luau::Location exportLocation(stat->location.begin, Luau::Position(stat->location.begin.line, stat->location.begin.column + 6));
            Luau::Location combined(exportLocation.begin, stat->typeLocation.end);
            if (contains(exportLocation) || contains(stat->typeLocation))
                return match("export_type", combined);
        }
        else if (contains(stat->typeLocation))
        {
            return match("type", stat->typeLocation);
        }
    }
    else if (auto stat = node->as<Luau::AstStatDeclareGlobal>())
    {
        if (contains(stat->declareLocation))
            return match("declare", stat->declareLocation);
    }
    else if (auto stat = node->as<Luau::AstStatDeclareFunction>())
    {
        if (contains(stat->declareLocation))
            return match("declare", stat->declareLocation);
        if (contains(stat->functionLocation))
            return match("function", stat->functionLocation);
    }
    else if (auto stat = node->as<Luau::AstStatDeclareExternType>())
    {
        // Luwu: `[export] declare extern type` is documented as one keyword. `classLocation` is the `type` token
        // (`class` only in upstream's legacy spelling, which Luwu rejects), so the words run from `declare` (or
        // `export`) to it.
        Luau::Position keywordsBegin = stat->exportLocation ? stat->exportLocation->begin : stat->declareLocation.begin;
        Luau::Location keywords(keywordsBegin, stat->classLocation.end);
        if (contains(keywords))
            return match("declare_extern_type", keywords);
        if (stat->extendsLocation && contains(*stat->extendsLocation))
            return match("extends", *stat->extendsLocation);
    }
    else if (auto stat = node->as<Luau::AstStatDeclareClass>())
    {
        // `class type Name` has no `declare`
        if (stat->declareLocation && contains(*stat->declareLocation))
            return match("declare", *stat->declareLocation);
        if (contains(stat->shape->keywordLocation))
            return match(stat->shape->isTrait ? "trait" : "class", stat->shape->keywordLocation);
    }
    else if (auto stat = node->as<Luau::AstStatClass>())
    {
        if (stat->exported)
        {
            // `exported` guarantees stat->location begins with the literal 6-character `export`
            // token (see luwu Parser.cpp's parseClassStat/parseExportValue) -- there's no
            // AstStatClass::exportLocation field, so this is the only way to recover its span.
            Luau::Location exportLocation(stat->location.begin, Luau::Position(stat->location.begin.line, stat->location.begin.column + 6));
            Luau::Location combined(exportLocation.begin, stat->keywordLocation.end);
            if (contains(exportLocation) || contains(stat->keywordLocation))
                return match(stat->isTrait ? "export_trait" : "export_class", combined);
        }
        else if (contains(stat->keywordLocation))
        {
            return match(stat->isTrait ? "trait" : "class", stat->keywordLocation);
        }
    }
    else if (node->is<Luau::AstExprConstantNil>())
    {
        return match("nil", node->location);
    }
    else if (auto boolExpr = node->as<Luau::AstExprConstantBool>())
    {
        return match(boolExpr->value ? "true" : "false", node->location);
    }

    return std::nullopt;
}

std::optional<std::string> commentDirectiveDocKey(const Luau::HotComment& hotcomment)
{
    // `content` is everything after the `!`, with trailing space trimmed: "strict", "optimize 2",
    // "nolint LocalShadow". The directive is its first word; an argument belongs to the directive
    // rather than standing on its own.
    size_t nameEnd = hotcomment.content.find_first_of(" \t");
    std::string name = hotcomment.content.substr(0, nameEnd);

    if (name.empty())
        return std::nullopt;

    std::string docKey = "directive_" + name;

    // Documentation is what makes a directive worth pointing at, so a directive we cannot explain is
    // left looking like the ordinary comment it behaves as.
    if (!getKeywordHoverDocs(docKey))
        return std::nullopt;

    return docKey;
}

std::optional<KeywordHoverMatch> findCommentDirectiveDocKeyAtPosition(const std::vector<Luau::HotComment>& hotcomments, Luau::Position position)
{
    for (const Luau::HotComment& hc : hotcomments)
        if (hc.location.containsClosed(position))
            if (auto docKey = commentDirectiveDocKey(hc))
                return KeywordHoverMatch{std::move(*docKey), hc.location};

    return std::nullopt;
}
