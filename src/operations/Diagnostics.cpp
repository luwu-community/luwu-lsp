#include "LSP/Diagnostics.hpp"

#include "LSP/Workspace.hpp"
#include "LSP/LanguageServer.hpp"
#include "LSP/Client.hpp"
#include "LSP/LuauExt.hpp"
#include "Luau/TimeTrace.h"
#include "LuauFileUtils.hpp"
#include "Luau/Error.h"

#include <algorithm>

/// Luwu (helpful subtyping errors): a type mismatch's explanation writes paths like `Drop#2` and `[i]`, and says
/// which notation it used rather than explaining it. The editor shows every diagnostic under the cursor
/// in one hover, so errors whose ranges overlap are grouped and the last of each group gets one legend
/// for everything the group used.
static void appendMismatchLegends(
    std::vector<lsp::Diagnostic>& items,
    const std::vector<std::pair<size_t, uint8_t>>& notations,
    const Luau::Helpifier& helpifier
)
{
    std::vector<std::pair<size_t, uint8_t>> ordered = notations;
    std::sort(
        ordered.begin(),
        ordered.end(),
        [&](const auto& a, const auto& b)
        {
            return items[a.first].range.start < items[b.first].range.start;
        }
    );

    size_t start = 0;
    while (start < ordered.size())
    {
        uint8_t notation = ordered[start].second;
        lsp::Position groupEnd = items[ordered[start].first].range.end;
        size_t end = start + 1;
        while (end < ordered.size() && !(groupEnd < items[ordered[end].first].range.start))
        {
            notation |= ordered[end].second;
            if (groupEnd < items[ordered[end].first].range.end)
                groupEnd = items[ordered[end].first].range.end;
            ++end;
        }

        std::string legend = Luau::mismatchNotationLegend(notation, helpifier);
        if (!legend.empty())
            items[ordered[end - 1].first].message += "\n\n" + legend;

        start = end;
    }
}

bool usingPullDiagnostics(const lsp::ClientCapabilities& capabilities)
{
    return capabilities.textDocument && capabilities.textDocument->diagnostic;
}

/// `--!trust` is a Luwu compiler directive; Luau has no such thing, so it's an error in a file that isn't a .luwu file.
/// Luwu's own linter accepts it anywhere, as it can't tell what kind of file it's linting.
static void reportLuwuOnlyDirectives(const Luau::SourceModule& module, const TextDocument* textDocument, std::vector<lsp::Diagnostic>& items)
{
    if (!textDocument || isLuwuFile(*textDocument))
        return;

    for (const Luau::HotComment& hotcomment : module.hotcomments)
    {
        if (hotcomment.content.substr(0, hotcomment.content.find_first_of(" \t")) != "trust")
            continue;

        lsp::Diagnostic diagnostic;
        diagnostic.source = "Luwu";
        diagnostic.code = "LuwuOnlyDirective";
        diagnostic.message = "'--!trust' is a Luwu directive and isn't supported in Luau files; rename this file to .luwu to use it";
        diagnostic.severity = lsp::DiagnosticSeverity::Error;
        diagnostic.range = {toUTF16(textDocument, hotcomment.location.begin), toUTF16(textDocument, hotcomment.location.end)};

        // This supersedes whatever the linter said about the directive (e.g. that the embedder doesn't enable it)
        items.erase(std::remove_if(items.begin(), items.end(),
                        [&](const lsp::Diagnostic& lint)
                        {
                            return lint.code == std::variant<std::string, int>{int(Luau::LintWarning::Code_CommentDirective)} &&
                                   lint.range == diagnostic.range;
                        }),
            items.end());
        items.emplace_back(diagnostic);
    }
}

static bool supportsRelatedDocuments(const lsp::ClientCapabilities& capabilities)
{
    return capabilities.textDocument && capabilities.textDocument->diagnostic && capabilities.textDocument->diagnostic->relatedDocumentSupport;
}

/// Compute a document diagnostics report for a single file (and potentially related files)
/// By default, this is called by the client for an open document. Hence we can expect that files are managed
/// However, we sometimes call this as part of reverse-dependency updates (see updateTextDocument), where the file may be unmanaged
/// In the default cause, we don't want to bother opening the file unnecessarily if it was closed.
lsp::DocumentDiagnosticReport WorkspaceFolder::documentDiagnostics(
    const lsp::DocumentDiagnosticParams& params, const LSPCancellationToken& cancellationToken, bool allowUnmanagedFiles)
{
    LUAU_TIMETRACE_SCOPE("WorkspaceFolder::documentDiagnostics", "LSP");
    if (!isReady)
    {
        lsp::DiagnosticServerCancellationData cancellationData{/*retriggerRequest: */ true};
        throw JsonRpcException(lsp::ErrorCode::ServerCancelled, "server not yet received configuration for diagnostics", cancellationData);
    }

    // TODO: should we apply a resultId and return an unchanged report if unchanged?
    lsp::DocumentDiagnosticReport report;
    std::unordered_map<Uri, std::vector<lsp::Diagnostic>, UriHash> relatedDiagnostics{};

    auto moduleName = fileResolver.getModuleName(params.textDocument.uri);
    TextDocumentPtr textDocument = allowUnmanagedFiles ? fileResolver.getOrCreateTextDocumentFromModuleName(moduleName)
                                                       : TextDocumentPtr(fileResolver.getTextDocument(params.textDocument.uri));
    if (!textDocument)
        return report; // Bail early with empty report - file was likely closed

    // Check the module
    // In the new solver, we end up calling `checkStrict` (retain type graphs), because documentation diagnostics is typically
    // on the file a user is working on. So, we will end up having to call checkStrict later for Hover etc. i.e., calling 2 typechecks
    // for no reason.
    // In the old solver, it doesn't really matter, because there is a differnce between module + moduleForAutocomplete. So we prefer
    // using checkSimple as we won't use the type graphs
    Luau::CheckResult cr =
        FFlag::LuauSolverV2 ? checkStrict(moduleName, cancellationToken, /* forAutocomplete= */ false) : checkSimple(moduleName, cancellationToken);

    throwIfCancelled(cancellationToken);

    // If there was an error retrieving the source module
    // Bail early with an empty report - it is likely that the file was closed
    auto sourceModule = frontend.getSourceModule(moduleName);
    if (!sourceModule)
        return report;

    auto config = client->getConfiguration(rootUri);

    // If the file is a definitions file, then don't display any diagnostics
    if (isDefinitionFile(params.textDocument.uri, config))
        return report;

    // Report Type Errors
    // Note that type errors can extend to related modules in the require graph - so we report related information here
    std::vector<std::pair<size_t, uint8_t>> mismatchNotations;
    Luau::ModulePtr checkedModule = frontend.moduleResolver.getModule(moduleName);
    for (auto& error : cr.errors)
    {
        if (error.moduleName == moduleName)
        {
            auto diagnostic = createTypeErrorDiagnostic(error, &fileResolver, *textDocument);
            if (checkedModule)
                linkNotes(diagnostic, error, checkedModule->notes, *textDocument);
            if (const auto* mismatch = Luau::get_if<Luau::TypeMismatch>(&error.data); mismatch && mismatch->explained && mismatch->explained->notation)
                mismatchNotations.emplace_back(report.items.size(), mismatch->explained->notation);
            report.items.emplace_back(diagnostic);
        }
        else if (supportsRelatedDocuments(client->capabilities))
        {
            auto uri = platform->resolveToRealPath(error.moduleName);
            if (!uri)
                continue;
            auto relatedTextDocument = fileResolver.getTextDocumentFromModuleName(error.moduleName);
            if (isIgnoredFile(*uri, config))
                continue;
            auto diagnostic = createTypeErrorDiagnostic(error, &fileResolver, relatedTextDocument);
            auto& currentDiagnostics = relatedDiagnostics[*uri];
            currentDiagnostics.emplace_back(diagnostic);
        }
    }

    appendMismatchLegends(report.items, mismatchNotations, Luau::Helpifier{config.diagnostics.showHelp});

    // Luwu: notes on code that an error elsewhere explains
    if (Luau::ModulePtr module = frontend.moduleResolver.getModule(moduleName))
    {
        for (const Luau::DiagnosticNote& note : module->notes)
            report.items.emplace_back(createNoteDiagnostic(note, *textDocument));
    }

    // Convert the related diagnostics map into an equivalent report
    if (supportsRelatedDocuments(client->capabilities) && !relatedDiagnostics.empty())
    {
        for (auto& [uri, diagnostics] : relatedDiagnostics)
        {
            // TODO: resultId?
            lsp::SingleDocumentDiagnosticReport subReport{lsp::DocumentDiagnosticReportKind::Full, std::nullopt, diagnostics};
            report.relatedDocuments.emplace(uri, subReport);
        }
    }

    // Report Lint Warnings
    // Lints only apply to the current file
    for (auto& error : cr.lintResult.errors)
    {
        auto diagnostic = createLintDiagnostic(error, *textDocument);
        diagnostic.severity = lsp::DiagnosticSeverity::Error; // Report this as an error instead
        report.items.emplace_back(diagnostic);
        if (auto note = createLintNoteDiagnostic(error, *textDocument))
            report.items.emplace_back(*note);
    }
    for (auto& error : cr.lintResult.warnings)
    {
        report.items.emplace_back(createLintDiagnostic(error, *textDocument));
        if (auto note = createLintNoteDiagnostic(error, *textDocument))
            report.items.emplace_back(*note);
    }

    // Luwu: an error only the compiler finds, such as an `@[inline]` call it can't inline
    if (const std::optional<CompileFailure>& compileError = compileErrorOf(moduleName, **textDocument))
        report.items.emplace_back(createCompileErrorDiagnostic(compileError->location, compileError->message, *textDocument));

    reportLuwuOnlyDirectives(*sourceModule, *textDocument, report.items);
    appendExternalDiagnostics(params.textDocument.uri, *textDocument, report.items);

    return report;
}

std::vector<Uri> WorkspaceFolder::findFilesForWorkspaceDiagnostics(const std::string& rootPath, const ClientConfiguration& config)
{
    LUAU_TIMETRACE_SCOPE("WorkspaceFolder::findFilesForWorkspaceDiagnostics", "LSP");

    std::vector<Uri> files{};
    Luau::FileUtils::traverseDirectoryRecursive(rootPath,
        [&](auto& path)
        {
            auto uri = Uri::file(path);
            auto ext = uri.extension();
            if (isEnabledSourceFileExtension(config.fileExtensions, ext) && !isDefinitionFile(uri, config))
            {
                files.push_back(uri);
            }
        });

    return files;
}

lsp::WorkspaceDiagnosticReport WorkspaceFolder::workspaceDiagnostics(const lsp::WorkspaceDiagnosticParams& params)
{
    LUAU_TIMETRACE_SCOPE("WorkspaceFolder::workspaceDiagnostics", "LSP");
    if (!isReady)
    {
        lsp::DiagnosticServerCancellationData cancellationData{/*retriggerRequest: */ true};
        throw JsonRpcException(lsp::ErrorCode::ServerCancelled, "server not yet received configuration for diagnostics", cancellationData);
    }

    lsp::WorkspaceDiagnosticReport workspaceReport;

    // Don't compute any workspace diagnostics for null workspace
    if (isNullWorkspace())
        return workspaceReport;

    auto config = client->getConfiguration(rootUri);

    // Find a list of files to compute diagnostics for
    auto files = findFilesForWorkspaceDiagnostics(rootUri.fsPath(), config);
    workspaceReport.items.reserve(files.size());

    for (auto uri : files)
    {
        lsp::WorkspaceDocumentDiagnosticReport documentReport;
        documentReport.uri = uri;
        documentReport.kind = lsp::DocumentDiagnosticReportKind::Full;

        // If we don't have workspace diagnostics enabled, or we are are ignoring this file
        // Then provide an empty report to clear the file diagnostics
        if (!config.diagnostics.workspace || isIgnoredFile(uri, config))
        {
            workspaceReport.items.emplace_back(documentReport);
            continue;
        }

        auto moduleName = fileResolver.getModuleName(uri);
        auto document = fileResolver.getTextDocument(uri);
        if (document)
            documentReport.version = document->version();

        // Compute new check result
        Luau::CheckResult cr = checkSimple(moduleName, /* cancellationToken= */ nullptr);

        // If there was an error retrieving the source module, disregard this file
        // TODO: should we file a diagnostic?
        auto sourceModule = frontend.getSourceModule(moduleName);
        if (!sourceModule)
            continue;

        documentReport.items.reserve(cr.errors.size() + cr.lintResult.errors.size() + cr.lintResult.warnings.size());

        // Report Type Errors
        // Only report errors for the current file
        Luau::ModulePtr checkedModule = frontend.moduleResolver.getModule(moduleName);
        for (auto& error : cr.errors)
        {
            if (error.moduleName == moduleName)
            {
                auto diagnostic = createTypeErrorDiagnostic(error, &fileResolver, document);
                if (checkedModule)
                    linkNotes(diagnostic, error, checkedModule->notes, document);
                documentReport.items.emplace_back(diagnostic);
            }
        }

        // Luwu: notes on code that an error elsewhere explains
        if (Luau::ModulePtr module = frontend.moduleResolver.getModule(moduleName))
        {
            for (const Luau::DiagnosticNote& note : module->notes)
                documentReport.items.emplace_back(createNoteDiagnostic(note, document));
        }

        // Report Lint Warnings
        for (auto& error : cr.lintResult.errors)
        {
            auto diagnostic = createLintDiagnostic(error, document);
            diagnostic.severity = lsp::DiagnosticSeverity::Error; // Report this as an error instead
            documentReport.items.emplace_back(diagnostic);
            if (auto note = createLintNoteDiagnostic(error, document))
                documentReport.items.emplace_back(*note);
        }
        for (auto& error : cr.lintResult.warnings)
        {
            documentReport.items.emplace_back(createLintDiagnostic(error, document));
            if (auto note = createLintNoteDiagnostic(error, document))
                documentReport.items.emplace_back(*note);
        }

        reportLuwuOnlyDirectives(*sourceModule, document, documentReport.items);
        appendExternalDiagnostics(uri, document, documentReport.items);

        workspaceReport.items.emplace_back(documentReport);
    }

    return workspaceReport;
}

void WorkspaceFolder::pushDiagnostics(const lsp::DocumentUri& uri, const size_t version)
{
    // Convert the diagnostics report into a series of diagnostics published for each relevant file
    lsp::DocumentDiagnosticParams params{lsp::TextDocumentIdentifier{uri}};

    try
    {
        auto diagnostics = documentDiagnostics(params, /* cancellationToken= */ nullptr);
        client->publishDiagnostics(lsp::PublishDiagnosticsParams{uri, version, diagnostics.items});
        if (!diagnostics.relatedDocuments.empty())
        {
            for (const auto& [relatedUri, relatedDiagnostics] : diagnostics.relatedDocuments)
            {
                if (relatedDiagnostics.kind == lsp::DocumentDiagnosticReportKind::Full)
                {
                    client->publishDiagnostics(lsp::PublishDiagnosticsParams{relatedUri, std::nullopt, relatedDiagnostics.items});
                }
            }
        }
    }
    catch (const JsonRpcException&)
    {
        // Server is not yet configured to send diagnostic messages
    }
}

void WorkspaceFolder::appendExternalDiagnostics(const Uri& uri, const TextDocument* textDocument, std::vector<lsp::Diagnostic>& items) const
{
    auto file = externalDiagnostics.find(uri);
    if (file == externalDiagnostics.end())
        return;

    for (const auto& [source, diagnostics] : file->second)
    {
        for (const ExternalDiagnostic& diagnostic : diagnostics)
            items.push_back(toLspDiagnostic(diagnostic, source, textDocument));
    }
}

/// The edits of `fix` in the editor's positions
static std::vector<lsp::TextEdit> lspEdits(const ExternalFix& fix, const TextDocument& textDocument)
{
    std::vector<lsp::TextEdit> edits;
    for (const ExternalEdit& edit : fix.edits)
        edits.push_back({{textDocument.convertPosition(edit.location.begin), textDocument.convertPosition(edit.location.end)}, edit.newText});
    return edits;
}

/// Whether `range` touches `location`
static bool touches(const Luau::Location& range, const Luau::Location& location)
{
    return !(range.end < location.begin || location.end < range.begin);
}

void WorkspaceFolder::appendExternalFixes(
    const Uri& uri, const TextDocument& textDocument, const Luau::Location& range, std::vector<lsp::CodeAction>& actions) const
{
    auto file = externalDiagnostics.find(uri);
    if (file == externalDiagnostics.end())
        return;

    for (const auto& [source, diagnostics] : file->second)
    {
        // The codes under the cursor that get a fix-all, because more of their diagnostics in the file have fixes
        std::vector<std::string> fixAllCodes;
        for (const ExternalDiagnostic& diagnostic : diagnostics)
        {
            if (!touches(range, diagnostic.location))
                continue;

            for (size_t index = 0; index < diagnostic.fixes.size(); ++index)
            {
                lsp::CodeAction action;
                action.title = diagnostic.fixes[index].title;
                action.kind = lsp::CodeActionKind::QuickFix;
                action.isPreferred = index == 0;
                action.diagnostics.push_back(toLspDiagnostic(diagnostic, source, &textDocument));
                action.edit = lsp::WorkspaceEdit{{{uri, lspEdits(diagnostic.fixes[index], textDocument)}}};
                actions.push_back(std::move(action));
            }

            if (!diagnostic.fixes.empty() && diagnostic.code &&
                std::find(fixAllCodes.begin(), fixAllCodes.end(), *diagnostic.code) == fixAllCodes.end())
                fixAllCodes.push_back(*diagnostic.code);
        }

        // Each diagnostic of the code takes its first fix
        for (const std::string& code : fixAllCodes)
        {
            lsp::CodeAction action;
            action.title = "Fix all '" + code + "' warnings in this file";
            action.kind = lsp::CodeActionKind::QuickFix;
            std::vector<lsp::TextEdit> edits;
            for (const ExternalDiagnostic& diagnostic : diagnostics)
            {
                if (diagnostic.code != code || diagnostic.fixes.empty())
                    continue;
                std::vector<lsp::TextEdit> fixEdits = lspEdits(diagnostic.fixes.front(), textDocument);
                edits.insert(edits.end(), fixEdits.begin(), fixEdits.end());
                action.diagnostics.push_back(toLspDiagnostic(diagnostic, source, &textDocument));
            }
            if (action.diagnostics.size() < 2)
                continue;
            action.edit = lsp::WorkspaceEdit{{{uri, std::move(edits)}}};
            actions.push_back(std::move(action));
        }
    }
}

std::vector<Uri> WorkspaceFolder::clearExternalDiagnostics(const std::string& source, const std::unordered_set<Uri, UriHash>& keep)
{
    std::vector<Uri> cleared;
    for (auto file = externalDiagnostics.begin(); file != externalDiagnostics.end();)
    {
        if (keep.count(file->first) == 0 && file->second.erase(source) > 0)
            cleared.push_back(file->first);

        if (file->second.empty())
            file = externalDiagnostics.erase(file);
        else
            ++file;
    }
    return cleared;
}

void WorkspaceFolder::pushExternalDiagnostics(const std::vector<Uri>& uris)
{
    for (const Uri& uri : uris)
    {
        if (const TextDocument* document = fileResolver.getTextDocument(uri))
        {
            pushDiagnostics(uri, document->version());
            continue;
        }

        // A file that isn't open has no type errors to show, only what other programs said about it
        std::vector<lsp::Diagnostic> items;
        appendExternalDiagnostics(uri, nullptr, items);
        client->publishDiagnostics(lsp::PublishDiagnosticsParams{uri, std::nullopt, items});
    }
}

/// Recompute all necessary diagnostics when we detect a configuration (or sourcemap) change
void WorkspaceFolder::recomputeDiagnostics(const ClientConfiguration& config)
{
    // Handle diagnostics if in push-mode
    if ((!client->capabilities.textDocument || !client->capabilities.textDocument->diagnostic))
    {
        // Recompute workspace diagnostics if requested
        if (config.diagnostics.workspace)
        {
            auto diagnostics = workspaceDiagnostics({});
            for (const auto& report : diagnostics.items)
            {
                if (report.kind == lsp::DocumentDiagnosticReportKind::Full)
                {
                    client->publishDiagnostics(lsp::PublishDiagnosticsParams{report.uri, report.version, report.items});
                }
            }
        }
        // Recompute diagnostics for all currently opened files
        else
        {
            for (const auto& [_, document] : fileResolver.managedFiles)
                pushDiagnostics(document.uri(), document.version());
        }
    }
    else
    {
        client->terminateWorkspaceDiagnostics();
        client->refreshWorkspaceDiagnostics();
    }
}

lsp::PartialResponse<lsp::WorkspaceDiagnosticReport> LanguageServer::workspaceDiagnostic(const lsp::WorkspaceDiagnosticParams& params)
{
    lsp::WorkspaceDiagnosticReport fullReport;

    for (auto& workspace : workspaceFolders)
    {
        auto report = workspace->workspaceDiagnostics(params);
        fullReport.items.insert(fullReport.items.end(), std::make_move_iterator(report.items.begin()), std::make_move_iterator(report.items.end()));
    }

    client->workspaceDiagnosticsToken = params.partialResultToken;
    if (params.partialResultToken)
    {
        // Send the initial report as a partial result, and allow streaming of further results
        client->sendProgress({params.partialResultToken.value(), fullReport});
        return std::nullopt;
    }
    else
    {
        return fullReport;
    }
}

void LSPClient::terminateWorkspaceDiagnostics(bool retriggerRequest)
{
    lsp::DiagnosticServerCancellationData cancellationData{retriggerRequest};

    if (this->workspaceDiagnosticsRequestId)
    {
        this->sendError(this->workspaceDiagnosticsRequestId,
            JsonRpcException(lsp::ErrorCode::ServerCancelled, "workspace diagnostics terminated", cancellationData));
    }

    this->workspaceDiagnosticsRequestId = std::nullopt;
    this->workspaceDiagnosticsToken = std::nullopt;
}
