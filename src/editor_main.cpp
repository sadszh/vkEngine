#include <editor/editor.hpp>
#include <system_error>

vke_common::Result<GLFWwindow *> initWindow(int width, int height)
{
    if (!glfwInit())
        return std::unexpected("Cannot initialize GLFW");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    auto *window = glfwCreateWindow(width, height, "Vulkan editor", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return std::unexpected("Cannot create GLFW window");
    }
    return window;
}

std::vector<vke_render::PassType> defaultPasses{
    vke_render::SHADOW_PASS,
    vke_render::GBUFFER_PASS,
    vke_render::DECAL_PASS,
    vke_render::SSAO_PASS,
    vke_render::DEFERRED_LIGHTING_PASS,
    vke_render::SKYBOX_RENDERER,
    vke_render::ATMOSPHERE_PASS,
    vke_render::TRANSPARENT_PASS,
    vke_render::TAA_PASS,
    vke_render::BLOOM_PASS,
    vke_render::TONE_MAPPING_PASS,
    vke_render::LAYERED_2D_RENDERER,
};

std::vector<std::unique_ptr<vke_render::RenderPassBase>> customPasses;

int wmain(int argc, wchar_t **argv)
{
    vke_common::Logger::Init(vke_common::LoggerOutput::Console);
    VKE_FATAL_IF(argc != 2, "Usage: editor.exe <path/to/editorconfig.json>")

    std::error_code pathError;
    const auto configPath = std::filesystem::absolute(std::filesystem::path(argv[1]), pathError);
    VKE_FATAL_IF(pathError, "Cannot resolve config path: {}", pathError.message())
    auto loadedConfig = vke_common::LoadJSON(configPath);
    VKE_FATAL_IF(!loadedConfig, "{}", loadedConfig.error())
    const auto &configJSON = *loadedConfig;
    auto validConfig = vke_editor::EditorConfig::ValidateJSON(configJSON);
    VKE_FATAL_IF(!validConfig, "{}: {}", vke_common::PathToUTF8(configPath), validConfig.error())
    auto initializedPaths = vke_common::Paths::Init(configPath,
                                                    vke_common::PathFromUTF8(configJSON.value("projectRoot", ".")),
                                                    vke_common::PathFromUTF8(configJSON.value("engineRoot", "")));
    VKE_FATAL_IF(!initializedPaths, "{}", initializedPaths.error())
    auto initializedConfig = vke_editor::EditorConfig::Init(configJSON);
    VKE_FATAL_IF(!initializedConfig, "{}", initializedConfig.error())
    auto *editorConfig = *initializedConfig;

    vke_common::Logger::SetOutput(vke_common::LoggerOutput::EngineUI);
    auto initializedWindow = initWindow(editorConfig->windowWidth, editorConfig->windowHeight);
    VKE_FATAL_IF(!initializedWindow, "{}", initializedWindow.error())
    GLFWwindow *window = *initializedWindow;
    vke_editor::Editor *editor = vke_editor::Editor::Init(
        window, *editorConfig,
        editorConfig->windowWidth, editorConfig->windowHeight,
        defaultPasses, customPasses);

    const std::string &scenePath = editorConfig->gameConfig->defaultScenePath;
    {
        auto sceneData = vke_common::AssetManager::LoadSceneFile(vke_common::Paths::Project(vke_common::PathFromUTF8(scenePath)));
        VKE_FATAL_IF(!sceneData, "Cannot read scene: {}", sceneData.error())
        auto prepared = vke_common::AssetManager::PrepareSceneData(*sceneData);
        VKE_FATAL_IF(!prepared, "Cannot prepare scene: {}", prepared.error())
        auto result = vke_common::SceneManager::Instantiate(*sceneData);
        VKE_FATAL_IF(!result, "Cannot instantiate scene: {}", result.error())
    }

    vke_common::InputManager::SetCursorMode(GLFW_CURSOR_NORMAL);

    glfwSetFramebufferSizeCallback(window, vke_editor::Editor::OnWindowResize);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (!editor->Update())
            glfwSetWindowShouldClose(vke_render::RenderEnvironment::GetInstance()->window, GLFW_TRUE);
    }
    vke_editor::Editor::WaitIdle();
    vke_editor::Editor::Dispose();
    vke_editor::EditorConfig::Dispose();
    vke_common::Logger::Dispose();

    return 0;
}
