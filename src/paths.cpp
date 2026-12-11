#include <paths.hpp>
#include <common.hpp>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

namespace vke_common
{
    std::filesystem::path Paths::projectRoot;
    std::filesystem::path Paths::engineRoot;

    std::filesystem::path PathFromUTF8(std::string_view text)
    {
        return std::filesystem::path(std::u8string(
            reinterpret_cast<const char8_t *>(text.data()), text.size()));
    }

    std::string PathToUTF8(const std::filesystem::path &path)
    {
        const auto text = path.generic_u8string();
        return std::string(reinterpret_cast<const char *>(text.data()), text.size());
    }

    Result<void> Paths::Init(const std::filesystem::path &configFile,
                             const std::filesystem::path &project, const std::filesystem::path &engine)
    {
        std::error_code error;
        const auto configPath = std::filesystem::absolute(configFile, error);
        if (error)
            return std::unexpected("Cannot resolve config path: " + error.message());
        const auto configDirectory = configPath.parent_path();
        auto resolvedProject = std::filesystem::weakly_canonical(configDirectory / project, error);
        if (error)
            return std::unexpected("Cannot resolve project root: " + error.message());
        std::filesystem::path resolvedEngine;
        if (!engine.empty())
        {
            resolvedEngine = std::filesystem::weakly_canonical(configDirectory / engine, error);
            if (error)
                return std::unexpected("Cannot resolve engine root: " + error.message());
        }
        else
        {
            std::wstring executable(32768, L'\0');
            const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
            if (length == 0 || length == executable.size())
                return std::unexpected("Cannot locate engine executable");
            executable.resize(length);
            // Executables live in <engine root>/out (or another single bin directory).
            resolvedEngine = std::filesystem::path(executable).parent_path().parent_path();
        }
        projectRoot = std::move(resolvedProject);
        engineRoot = std::move(resolvedEngine);
        return {};
    }

    const std::filesystem::path &Paths::ProjectRoot() { return projectRoot; }

    std::filesystem::path Paths::resolve(const std::filesystem::path &root, const std::filesystem::path &path)
    {
        VKE_FATAL_IF(root.empty(), "Paths must be initialized before loading files")
        const auto normalized = path.lexically_normal();
        VKE_FATAL_IF(path.has_root_path() || (!normalized.empty() && *normalized.begin() == ".."), "Expected a validated relative path: {}", PathToUTF8(path))
        return (root / normalized).lexically_normal();
    }

    std::filesystem::path Paths::Project(const std::filesystem::path &path) { return resolve(projectRoot, path); }
    std::filesystem::path Paths::Engine(const std::filesystem::path &path) { return resolve(engineRoot, path); }

    Result<std::filesystem::path> Paths::ProjectRelative(const std::filesystem::path &path)
    {
        VKE_FATAL_IF(projectRoot.empty(), "Paths must be initialized before loading files")
        std::error_code error;
        const auto full = std::filesystem::weakly_canonical(path.is_absolute() ? path : projectRoot / path, error);
        if (error)
            return std::unexpected("Cannot resolve path: " + error.message());
        const auto relative = full.lexically_relative(projectRoot);
        if (relative.empty() || relative.has_root_path() || *relative.begin() == "..")
            return std::unexpected("File is outside the project: " + PathToUTF8(path));
        return relative;
    }
}
