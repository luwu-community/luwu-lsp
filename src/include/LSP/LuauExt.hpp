#pragma once
#include <functional>
#include <optional>
#include "Luau/AstQuery.h"
#include "Luau/Frontend.h"
#include "Luau/Scope.h"
#include "Luau/ToString.h"
#include "LSP/WorkspaceFileResolver.hpp"
#include "Protocol/Structures.hpp"
#include "Protocol/Diagnostics.hpp"

#include "nlohmann/json.hpp"

namespace types
{
std::optional<std::string> getTypeName(Luau::TypeId typeId);

bool isMetamethod(const Luau::Name& name);

std::optional<nlohmann::json> parseDefinitionsFileMetadata(const std::string& definitions);

Luau::LoadDefinitionFileResult registerDefinitions(
    Luau::Frontend& frontend, Luau::GlobalTypes& globals, const std::string& packageName, const std::string& definitions);

using NameOrExpr = std::variant<std::string, Luau::AstExpr*>;

// Converts a FTV and function call to a nice string
// In the format "function NAME(args): ret"
struct ToStringNamedFunctionOpts
{
    bool hideTableKind = false;
    bool multiline = false;
    bool hideFirstParameter = false;
    // If true, the first parameter (`self`) is printed bare (`self`) with no type annotation,
    // rather than being hidden entirely. Ignored unless hideFirstParameter is false.
    bool hideFirstParameterType = false;
    // Indentation of the line the signature is printed on (matching the "function"/"public"
    // keyword). When the signature has more than 3 parameters, they're broken out one per line,
    // indented one level deeper than this, with the closing "): ReturnType" brought back to this
    // indentation -- Rust-style. Ignored when `multiline` is set.
    std::string baseIndent = "";
};

// Wraps any over-long function-type line of a printed type (a table property whose type is a
// function, say) Rust-style with one parameter per line -- the same treatment a long named function
// signature gets -- so a hover doesn't run off the side of the screen.
std::string formatLongFunctionTypeLines(const std::string& typeString);

// Luwu: `Ok<T> | Err<E>` and `Some<T> | none` are what `Result<T, E>` and `Option<T>` expand to, and ToString prints the
// union's members. These name each such union in a type for ToStringOptions::repeatedTypeNames
// (`Result<string, error>`), in place of its members.
struct CollectionsTypeNames
{
    Luau::DenseHashMap<Luau::TypeId, std::string> names{nullptr};
    // The type arguments of every union named, in the order they were found. They print inside the name, where
    // ToString records no span for them.
    std::vector<Luau::TypeId> typeArguments;
    struct Union
    {
        std::string name;
        // The `Ok` and `Err` (or `Some`) classes it holds
        std::vector<Luau::TypeId> classes;
    };
    // Every union named, outermost first
    std::vector<Union> unions;
};

void nameCollectionsTypes(Luau::TypeId ty, CollectionsTypeNames& names, const Luau::ToStringOptions& opts);
void nameCollectionsTypes(Luau::TypePackId tp, CollectionsTypeNames& names, const Luau::ToStringOptions& opts);

// Whether `ty` is one of Luwu's builtin classes: `Ok`, `Err`, `Some`, or one of the `collections` library's (`Vec`, ...)
bool isCollectionsClass(Luau::TypeId ty);

std::string toStringNamedFunction(const Luau::ModulePtr& module, const Luau::FunctionType* ftv, const NameOrExpr nameOrFuncExpr,
    std::optional<Luau::ScopePtr> scope = std::nullopt, const ToStringNamedFunctionOpts& opts = {});

std::string toStringReturnType(Luau::TypePackId retTypes, Luau::ToStringOptions options = {});
Luau::ToStringResult toStringReturnTypeDetailed(Luau::TypePackId retTypes, Luau::ToStringOptions options = {});

// Duplicated from Luau/TypeInfer.h, since its static
std::optional<Luau::AstExpr*> matchRequire(const Luau::AstExprCall& call);

std::optional<lsp::Location> getTypeLocation(Luau::TypeId ty, WorkspaceFileResolver* fileResolver);

// Finds the innermost class statement in `root` containing `position`, including positions inside
// its methods -- unlike `findClassStatContainingPosition`, which only counts the class body itself.
Luau::AstStatClass* findEnclosingClassStat(Luau::AstStatBlock* root, const Luau::Position& position);

// Finds the innermost class statement in `root` whose body contains `position`, if any.
Luau::AstStatClass* findClassStatContainingPosition(Luau::AstStatBlock* root, const Luau::Position& position);

// Finds every reference to a class's own name: its declaration, all value usages (constructor
// calls, static/method access via `ClassName.member`, passing the class around), and all type
// annotation usages (`local x: ClassName`).
std::vector<Luau::Location> findClassNameReferences(const Luau::SourceModule& source, Luau::AstStatClass* classStat);

// A field, method, or static function of a class or trait, identified by where it's declared: the
// declaring module and the location of the member's name.
struct ClassMemberOrigin
{
    Luau::ModuleName moduleName;
    Luau::Location location;

    bool operator==(const ClassMemberOrigin& other) const
    {
        return moduleName == other.moduleName && location == other.location;
    }
};

// The declaration that a `.name`/`:name` access on a value of type `ty` resolves to, if `ty` is a
// class, object, trait, or trait intersection type with that member. A member a class gets from a
// trait it implements resolves to the trait's declaration.
std::optional<ClassMemberOrigin> findClassMemberOrigin(Luau::TypeId ty, const Luau::Name& name);

// The declarations of the members named `name` on the traits `ty` implements (directly, or through
// `needs`): what a class's own member of that name overrides or fulfills.
std::vector<ClassMemberOrigin> findImplementedTraitMemberOrigins(Luau::TypeId ty, const Luau::Name& name);

// If `ty` is (or is nominally related to, via the class/object relation) the extern type produced
// by some class statement in `root`, returns that class statement.
Luau::AstStatClass* findClassStatFromExternType(Luau::AstStatBlock* root, Luau::TypeId ty);

} // namespace types

// TODO: should upstream this
Luau::AstNode* findNodeOrTypeAtPosition(const Luau::SourceModule& source, Luau::Position pos);
Luau::AstNode* findNodeOrTypeAtPositionClosed(const Luau::SourceModule& source, Luau::Position pos);
/// Luwu Pattern Matching: each name `pattern` binds (`Cat(name)`, `Pod {x}`, `.(a, .. as rest)`), declared where it's
/// written in the pattern. Nested patterns are their own AstExprMatchPattern, which a visitor reaches on its own.
void forEachPatternBinding(const Luau::AstExprMatchPattern& pattern, const std::function<void(Luau::AstLocal*)>& f);
/// Luwu Pattern Matching: the name in each `case name ...` arm of `arms`
void forEachArmBinding(const Luau::AstArray<Luau::AstMatchArm>& arms, const std::function<void(Luau::AstLocal*)>& f);

Luau::ExprOrLocal findExprOrLocalAtPositionClosed(const Luau::SourceModule& source, Luau::Position pos);
std::vector<Luau::Location> findSymbolReferences(const Luau::SourceModule& source, Luau::Symbol symbol);
std::vector<Luau::Location> findTypeReferences(const Luau::SourceModule& source, const Luau::Name& typeName, std::optional<const Luau::Name> prefix);

// The top-level `type function` statement in `root` named `name`, if any.
Luau::AstStatTypeFunction* findTypeFunctionStat(Luau::AstStatBlock* root, const Luau::Name& name);
// The type function named under the cursor: at its declaration, or at a call to it from inside a type function body
// (where other type functions are in scope as values, and parse as globals). Type usages (`Name<T>`) aren't included.
Luau::AstStatTypeFunction* findTypeFunctionAtPosition(const Luau::SourceModule& source, Luau::Position pos);
// Every reference to `typeFunction` within `source`: its declared name, its type usages, and calls to it from type
// function bodies.
std::vector<Luau::Location> findTypeFunctionReferences(const Luau::SourceModule& source, Luau::AstStatTypeFunction* typeFunction);

std::optional<Luau::Location> getLocation(Luau::TypeId type);

std::optional<Luau::Location> lookupTypeLocation(const Luau::Scope& deepScope, const Luau::Name& name);

struct TypeDefinition
{
    Luau::ModuleName moduleName;
    Luau::Location location;
};

// The class statement a class, trait or object type comes from
std::optional<TypeDefinition> classDefinition(Luau::TypeId ty);

// Where the type `name` seen from `scope` in `moduleName` is declared, which can be another module
std::optional<TypeDefinition> lookupTypeDefinition(const Luau::Scope& scope, const Luau::Name& name, const Luau::ModuleName& moduleName);

// An attribute under the cursor, e.g. `@[deprecated { use = "dog" }]`.
struct AttributeAtPosition
{
    Luau::AstAttr* attr = nullptr;
    // The node the attribute is written on: a table (value or type) for one of its fields, a class for the
    // class or one of its fields, a function, a local, and so on.
    Luau::AstNode* owner = nullptr;
    // The argument field the cursor is on, its key or its value, e.g. `use`.
    std::optional<std::string> field;
    // That field's value, when it is a string.
    Luau::AstExprConstantString* fieldValue = nullptr;
    // The key or value the cursor is on.
    Luau::Location fieldRange;
};

std::optional<AttributeAtPosition> findAttributeAtPosition(const Luau::SourceModule& source, Luau::Position pos);

// Where the name in `use = "name"` is declared: a field next to the one the attribute is on, or else a value
// or type in scope.
std::optional<Luau::Location> resolveAttributeUse(const AttributeAtPosition& attribute, const Luau::Scope& scope, const std::string& name);

struct PropLookup
{
    Luau::TypeId baseTableTy;
    Luau::Property property;
};

std::vector<PropLookup> lookupProp(const Luau::TypeId& parentType, const Luau::Name& name);
std::optional<Luau::ModuleName> lookupImportedModule(const Luau::Scope& deepScope, const Luau::Name& name);

// Converts a UTF-8 position to a UTF-16 position, using the provided text document if available
// NOTE: if the text document doesn't exist, we perform no conversion, so the positioning may be
// incorrect
lsp::Position toUTF16(const TextDocument* textDocument, const Luau::Position& position);

lsp::Diagnostic createTypeErrorDiagnostic(const Luau::TypeError& error, Luau::FileResolver* fileResolver, const TextDocument* textDocument = nullptr);
// Luwu: an error compiling the document, labeled CompileError
lsp::Diagnostic createCompileErrorDiagnostic(const Luau::Location& location, const std::string& message, const TextDocument* textDocument);
// Luwu: a note (Module::notes) on code an error elsewhere explains, shown less prominently than an error
lsp::Diagnostic createNoteDiagnostic(const Luau::DiagnosticNote& note, const TextDocument* textDocument);
// Luwu: links an error's diagnostic to the notes about it (`notes` whose origin is the error's location), such as where
// a mismatched property is declared
void linkNotes(lsp::Diagnostic& diagnostic, const Luau::TypeError& error, const std::vector<Luau::DiagnosticNote>& notes, const TextDocument* textDocument);
lsp::Diagnostic createLintDiagnostic(const Luau::LintWarning& lint, const TextDocument* textDocument = nullptr);
// Luwu: the information diagnostic at a lint's `noteLocation`, when it has one
std::optional<lsp::Diagnostic> createLintNoteDiagnostic(const Luau::LintWarning& lint, const TextDocument* textDocument);
lsp::Diagnostic createParseErrorDiagnostic(const Luau::ParseError& error, const TextDocument* textDocument = nullptr);

bool isGetService(const Luau::AstExpr* expr);
bool isRequire(const Luau::AstExpr* expr);
bool isMethod(const Luau::FunctionType* ftv);
bool isOverloadedMethod(Luau::TypeId ty);
std::optional<Luau::TypeId> findCallMetamethod(Luau::TypeId type);