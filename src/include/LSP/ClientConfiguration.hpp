#pragma once
#include <vector>
#include "nlohmann/json.hpp"
#include "Protocol/LanguageFeatures.hpp"

struct ClientDiagnosticsConfiguration
{
    /// Whether to also compute diagnostics for dependents when a file changes
    bool includeDependents = true;
    /// Whether to compute diagnostics for a whole workspace
    bool workspace = false;
    /// Whether to use expressive DM types in the diagnostics typechecker
    bool strictDatamodelTypes = false;
    /// Luwu: whether diagnostics carry help: the `Help (...)` paragraphs, and the diagnostics that are only help
    bool showHelp = true;
    /// Luwu: the port on 127.0.0.1 where other programs can post diagnostics, or 0 to take none
    int externalPort = 0;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    ClientDiagnosticsConfiguration, includeDependents, workspace, strictDatamodelTypes, showHelp, externalPort)

struct ClientRobloxSourcemapConfiguration
{
    /// Whether Rojo sourcemap-related features are enabled
    bool enabled = true;
    /// Whether we should autogenerate the Rojo sourcemap by calling `rojo sourcemap`
    bool autogenerate = true;
    /// The project file to generate a sourcemap for
    std::string rojoProjectFile = "default.project.json";
    /// Whether non script instances should be included in the generated sourcemap
    bool includeNonScripts = true;
    // The sourcemap file name
    std::string sourcemapFile = "sourcemap.json";
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    ClientRobloxSourcemapConfiguration, enabled, autogenerate, rojoProjectFile, includeNonScripts, sourcemapFile);

struct ClientTypesConfiguration
{
    /// Whether Roblox-related definitions should be supported
    /// DEPRECATED: USE `platform.type` INSTEAD
    bool roblox = true;
    /// Any definition files to load globally
    std::unordered_map<std::string, std::string> definitionFiles{};
    /// A list of globals to remove from the global scope. Accepts full libraries or particular functions (e.g., `table` or `table.clone`)
    std::vector<std::string> disabledGlobals{};
};

// TODO: ser/de defined manually to retain backwards compatibility of 'definitionsFiles' being an array
inline void to_json(nlohmann::json& nlohmann_json_j, const ClientTypesConfiguration& nlohmann_json_t)
{
    NLOHMANN_JSON_EXPAND(NLOHMANN_JSON_PASTE(NLOHMANN_JSON_TO, roblox, definitionFiles, disabledGlobals))
}
inline void from_json(const nlohmann::json& json, ClientTypesConfiguration& object)
{
    if (json.contains("roblox"))
        json["roblox"].get_to(object.roblox);
    if (json.contains("disabledGlobals"))
        json["disabledGlobals"].get_to(object.disabledGlobals);
    if (json.contains("definitionFiles"))
    {
        if (json["definitionFiles"].is_object())
            json["definitionFiles"].get_to(object.definitionFiles);
        else
        {
            // Backwards compatibility, randomise the packageName of the definitionFiles
            size_t backwardsCompatibilityNameSuffix = 1;
            for (const auto& definition : json["definitionFiles"].get<std::vector<std::string>>())
            {
                std::string packageName = "@roblox" + std::to_string(backwardsCompatibilityNameSuffix);
                object.definitionFiles.emplace(packageName, definition);
                backwardsCompatibilityNameSuffix += 1;
            }
        }
    }
}

enum struct InlayHintsParameterNamesConfig
{
    None,
    Literals,
    All
};
NLOHMANN_JSON_SERIALIZE_ENUM(InlayHintsParameterNamesConfig, {
                                                                 {InlayHintsParameterNamesConfig::None, "none"},
                                                                 {InlayHintsParameterNamesConfig::Literals, "literals"},
                                                                 {InlayHintsParameterNamesConfig::All, "all"},
                                                             })

struct ClientInlayHintsConfiguration
{
    InlayHintsParameterNamesConfig parameterNames = InlayHintsParameterNamesConfig::None;
    bool variableTypes = false;
    bool parameterTypes = false;
    bool functionReturnTypes = false;
    bool hideHintsForErrorTypes = false;
    bool hideHintsForMatchingParameterNames = true;
    size_t typeHintMaxLength = 50;
    /// Whether type inlay hints should be made insertable
    bool makeInsertable = true;
    /// Whether to show a trailing hint on the `end` of long functions/loops/classes naming what
    /// they close, similar to rust-analyzer's closing brace hints.
    bool blockEndHints = true;
    /// Minimum number of lines a block must span (from its opening keyword to `end`) before a
    /// block end hint is shown for it.
    size_t blockEndHintsMinLines = 35;
    /// Luwu: show the compiler's remarks (what it inlined, unrolled, couldn't optimize) at the end of the lines they're
    /// about, for a module compiled the way the runtime would compile it.
    bool compilerRemarks = false;

    inline bool operator==(const ClientInlayHintsConfiguration& rhs) const
    {
        return this->parameterNames == rhs.parameterNames && this->variableTypes == rhs.variableTypes && this->parameterTypes == rhs.parameterTypes &&
               this->functionReturnTypes == rhs.functionReturnTypes && this->hideHintsForErrorTypes == rhs.hideHintsForErrorTypes &&
               this->hideHintsForMatchingParameterNames == rhs.hideHintsForMatchingParameterNames && this->typeHintMaxLength == rhs.typeHintMaxLength &&
               this->blockEndHints == rhs.blockEndHints && this->blockEndHintsMinLines == rhs.blockEndHintsMinLines &&
               this->compilerRemarks == rhs.compilerRemarks;
    }

    inline bool operator!=(const ClientInlayHintsConfiguration& rhs) const
    {
        return !(*this == rhs);
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientInlayHintsConfiguration, parameterNames, variableTypes, parameterTypes, functionReturnTypes,
    hideHintsForErrorTypes, hideHintsForMatchingParameterNames, typeHintMaxLength, makeInsertable, blockEndHints, blockEndHintsMinLines,
    compilerRemarks);

struct ClientHoverConfiguration
{
    bool enabled = true;
    bool showTableKinds = false;
    bool multilineFunctionDefinitions = false;
    bool strictDatamodelTypes = true;
    bool includeStringLength = true;
    lsp::HoverVerbosity verbosity = lsp::HoverVerbosity::Medium;
    // Luwu Traits: whether a hover expands the traits of what it's about, rather than only naming them
    bool showTraits = false;
    // Luwu: how a hover prints types, as the options `types.format` takes (`{ "expand": "all", "comments": 60 }`), over
    // the hover's own defaults (multiline, property comments 80 wide)
    nlohmann::json typeFormat = nlohmann::json::object();
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientHoverConfiguration, enabled, showTableKinds, multilineFunctionDefinitions,
    strictDatamodelTypes, includeStringLength, verbosity, showTraits, typeFormat);

// Luwu: how doc comments read in the editor
struct ClientDocumentationConfiguration
{
    // Colour Moonwave's tags (`--- @param name ...`) in Luau files, through semantic tokens; the grammar doesn't colour
    // `@` at all, so `@std/fs` in prose isn't mistaken for a tag. Never in Luwu files: Moonwave can't parse Luwu.
    bool highlightMoonwaveTags = true;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientDocumentationConfiguration, highlightMoonwaveTags);

enum struct ImportRequireStyle
{
    Auto,
    AlwaysRelative,
    AlwaysAbsolute,
};
NLOHMANN_JSON_SERIALIZE_ENUM(ImportRequireStyle, {
                                                     {ImportRequireStyle::Auto, "auto"},
                                                     {ImportRequireStyle::AlwaysRelative, "alwaysRelative"},
                                                     {ImportRequireStyle::AlwaysAbsolute, "alwaysAbsolute"},
                                                 })

struct ClientCompletionImportsStringRequiresConfiguration
{
    // Whether to use string requires when auto-importing requires (roblox platform only)
    bool enabled = false;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientCompletionImportsStringRequiresConfiguration, enabled);

struct ClientCompletionImportsConfiguration
{
    /// Whether we should suggest automatic imports in completions
    bool enabled = true;
    /// Whether services should be suggested in auto-import
    bool suggestServices = true;
    /// When non-empty, only show the services listed when auto-importing
    std::vector<std::string> includedServices{};
    /// Do not show any of the listed services when auto-importing
    std::vector<std::string> excludedServices{};
    /// Whether requires should be suggested in auto-import
    bool suggestRequires = true;
    /// The style of the auto-imported require
    ImportRequireStyle requireStyle = ImportRequireStyle::Auto;
    ClientCompletionImportsStringRequiresConfiguration stringRequires;
    /// Whether services and requires should be separated by an empty line
    bool separateGroupsWithLine = false;
    /// Files that match these globs will not be shown during auto-import
    std::vector<std::string> ignoreGlobs{"**/_Index/**"};
    /// Whether to use `const` instead of `local` for auto-imported declarations
    bool useConst = false;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientCompletionImportsConfiguration, enabled, suggestServices, includedServices, excludedServices,
    suggestRequires, requireStyle, stringRequires, separateGroupsWithLine, ignoreGlobs, useConst);

struct ClientCompletionAnonymousAutofillConfiguration
{
    /// Whether to show the "function (anonymous autofilled)" generated function completion entry
    bool enabled = true;
    /// Whether to include type annotations in the generated function snippet
    bool addTypeAnnotations = true;
    /// Whether to add snippet tabstops on each parameter name for quick editing
    bool addTabstopForParameters = true;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientCompletionAnonymousAutofillConfiguration, enabled, addTypeAnnotations, addTabstopForParameters);

struct ClientCompletionConfiguration
{
    bool enabled = true;
    /// Whether to automatically autocomplete end
    bool autocompleteEnd = false;
    /// Whether we should suggest automatic imports in completions
    /// DEPRECATED: USE `completion.imports.enabled` INSTEAD
    bool suggestImports = false;
    /// Automatic imports configuration
    ClientCompletionImportsConfiguration imports{};
    /// Automatically add parentheses to a function call
    bool addParentheses = true;
    /// If parentheses are added, include a $0 tabstop after the parentheses
    bool addTabstopAfterParentheses = true;
    /// If parentheses are added, fill call arguments with parameter names
    bool fillCallArguments = true;
    /// Whether to show non-function properties when performing a method call with a colon
    bool showPropertiesOnMethodCall = false;
    /// Whether to show keywords (`if` / `then` / `and` / etc.) during autocomplete
    bool showKeywords = true;
    /// Whether to show the "function (anonymous autofilled)" generated function entry
    /// DEPRECATED: USE `completion.anonymousAutofilledFunction.enabled` INSTEAD
    bool showAnonymousAutofilledFunction = true;
    /// Configuration for the anonymous autofilled function completion entry
    ClientCompletionAnonymousAutofillConfiguration anonymousAutofilledFunction{};
    /// Whether to show deprecated items in autocomplete suggestions
    bool showDeprecatedItems = true;
    /// Enables the fragment autocomplete system for performance improvements
    bool enableFragmentAutocomplete = true;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientCompletionConfiguration, enabled, autocompleteEnd, suggestImports, imports, addParentheses,
    addTabstopAfterParentheses, fillCallArguments, showPropertiesOnMethodCall, showKeywords, showAnonymousAutofilledFunction, anonymousAutofilledFunction,
    showDeprecatedItems, enableFragmentAutocomplete);

struct ClientSignatureHelpConfiguration
{
    bool enabled = true;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientSignatureHelpConfiguration, enabled);

struct ClientRequireConfiguration
{
    // DEPRECATED: USE NEW REQUIRE-BY-STRING SEMANTICS INSTEAD.
    bool useOriginalRequireByStringSemantics = false;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientRequireConfiguration, useOriginalRequireByStringSemantics);

struct ClientIndexConfiguration
{
    /// Whether the whole workspace should be indexed. If disabled, only limited support is
    // available for features such as "Find All References" and "Rename"
    bool enabled = true;
    /// The maximum amount of files that can be indexed
    size_t maxFiles = 10000;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientIndexConfiguration, enabled, maxFiles);

struct ClientFFlagsConfiguration
{
    // NOTE: THE ENABLEBYDEFAULT AND SYNC FLAGS ARE INVERTED IN THE VSCODE DEFAULTS
    // WE USE THIS SO THAT THE DEFAULTS ARE REASONABLE FOR THE CLI

    /// Enable all (boolean) Luau FFlags by default. These flags can later be overriden by `#luau-lsp.fflags.override#` and `#luau-lsp.fflags.sync#`
    bool enableByDefault = true;
    /// Enables the flags required for Luau's new type solver. These flags can be overriden by `#luau-lsp.fflags.override#`
    bool enableNewSolver = true;
    // Sync currently enabled FFlags with Roblox's published FFlags.\nThis currently only syncs FFlags which begin with 'Luau'
    bool sync = false;
    // Override FFlags passed to Luau
    std::unordered_map<std::string, std::string> override;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientFFlagsConfiguration, enableByDefault, enableNewSolver, sync, override);

struct ClientBytecodeConfiguration
{
    int debugLevel = 1;
    int typeInfoLevel = 1;
    std::string vectorLib = "Vector3";
    std::string vectorCtor = "new";
    std::string vectorType = "Vector3";
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientBytecodeConfiguration, debugLevel, typeInfoLevel, vectorLib, vectorCtor, vectorType)

struct ClientFormatConfiguration
{
    /// Whether to convert single/double quotes to backticks when typing `{` inside strings
    bool convertQuotes = false;
    /// Whether to rewrite a bare attribute to its bracketed form when typing `{` after it, since only the
    /// bracketed form takes arguments: `@deprecated {` becomes `@[deprecated {}]`
    bool bracketAttributeArguments = true;
    /// Whether to insert a comma after a table element when typing `(`, `{` or a quote at the end of its line
    bool insertMissingComma = true;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientFormatConfiguration, convertQuotes, bracketAttributeArguments, insertMissingComma);

struct ClientPluginFileSystemConfiguration
{
    /// Whether filesystem access is enabled for plugins
    bool enabled = false;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientPluginFileSystemConfiguration, enabled)

struct ClientPluginConfiguration
{
    /// Whether plugins are enabled
    bool enabled = false;
    /// Paths to plugin Luau scripts
    std::vector<std::string> paths{};
    /// Timeout for plugin execution in milliseconds
    size_t timeoutMs = 5000;
    /// Configuration for plugin filesystem access
    ClientPluginFileSystemConfiguration fileSystem{};
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientPluginConfiguration, enabled, paths, timeoutMs, fileSystem)

enum struct LSPPlatformConfig
{
    Standard,
    Roblox
};
NLOHMANN_JSON_SERIALIZE_ENUM(LSPPlatformConfig, {
                                                    {LSPPlatformConfig::Standard, "standard"},
                                                    {LSPPlatformConfig::Roblox, "roblox"},
                                                })

struct ClientPlatformConfiguration
{
    LSPPlatformConfig type = LSPPlatformConfig::Standard;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientPlatformConfiguration, type);

// These are the passed configuration options by the client, prefixed with `luau-lsp.`
// Here we also define the default settings
struct ClientConfiguration
{
    /// Whether to automatically autocomplete end
    /// DEPRECATED: Use completion.autocompleteEnd instead
    bool autocompleteEnd = false;
    /// The file extensions (without a leading dot) this server is responsible for. A file whose
    /// extension we understand but that isn't listed here belongs to whichever language server
    /// does own it: we neither index it nor report diagnostics for it. Requires still resolve
    /// across extensions either way, so a `.luwu` module can require a `.luau` one. `.lua` files are only served
    /// when this lists `lua`.
    std::vector<std::string> fileExtensions{"luwu", "luau", "luwon"};
    /// Wally's `_Index`, and pesde's `luau_packages` with the `.pesde` store under it: dependencies, not the user's code
    std::vector<std::string> ignoreGlobs{"**/_Index/**", "**/luau_packages/**", "**/.pesde/**"};
    ClientPlatformConfiguration platform{};
    ClientRobloxSourcemapConfiguration sourcemap{};
    ClientDiagnosticsConfiguration diagnostics{};
    ClientTypesConfiguration types{};
    ClientInlayHintsConfiguration inlayHints{};
    ClientHoverConfiguration hover{};
    ClientDocumentationConfiguration documentation{};
    ClientCompletionConfiguration completion{};
    ClientSignatureHelpConfiguration signatureHelp{};
    ClientRequireConfiguration require{};
    ClientIndexConfiguration index{};
    ClientFFlagsConfiguration fflags{};
    ClientBytecodeConfiguration bytecode{};
    ClientFormatConfiguration format{};
    ClientPluginConfiguration plugins{};
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(ClientConfiguration, autocompleteEnd, fileExtensions, ignoreGlobs, platform, sourcemap, diagnostics,
    types, inlayHints, hover, documentation, completion, signatureHelp, require, index, fflags, bytecode, format, plugins);
