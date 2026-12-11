#include <engine.hpp>
#include <system_error>

vke_common::Result<GLFWwindow *> initWindow(int width, int height)
{
    if (!glfwInit())
        return std::unexpected("Cannot initialize GLFW");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    auto *window = glfwCreateWindow(width, height, "Vulkan window", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return std::unexpected("Cannot create GLFW window");
    }
    return window;
}

int wmain(int argc, wchar_t **argv)
{
    VKE_FATAL_IF(argc != 2, "arg count mismatch")
    std::error_code pathError;
    const auto configPath = std::filesystem::absolute(std::filesystem::path(argv[1]), pathError);
    VKE_FATAL_IF(pathError, "Cannot resolve config path: {}", pathError.message())
    auto loadedConfig = vke_common::LoadJSON(configPath);
    VKE_FATAL_IF(!loadedConfig, "{}", loadedConfig.error())
    const auto &configJSON = *loadedConfig;
    auto validConfig = vke_common::GameConfig::ValidateJSON(configJSON);
    VKE_FATAL_IF(!validConfig, "{}: {}", vke_common::PathToUTF8(configPath), validConfig.error())
    auto initializedPaths = vke_common::Paths::Init(configPath,
                                                    vke_common::PathFromUTF8(configJSON.value("projectRoot", ".")),
                                                    vke_common::PathFromUTF8(configJSON.value("engineRoot", "")));
    VKE_FATAL_IF(!initializedPaths, "{}", initializedPaths.error())
    vke_common::GameConfig::Init(configJSON);
    const vke_common::GameConfig *gameConfig = vke_common::GameConfig::GetInstance();

    std::vector<vke_render::PassType> passes = {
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
        vke_render::LAYERED_2D_RENDERER};
    std::vector<std::unique_ptr<vke_render::RenderPassBase>> customPasses;

    auto initializedWindow = initWindow(gameConfig->windowWidth, gameConfig->windowHeight);
    VKE_FATAL_IF(!initializedWindow, "{}", initializedWindow.error())
    GLFWwindow *window = *initializedWindow;
    vke_common::Engine *engine = vke_common::Engine::Init(window, *gameConfig, nullptr, passes, customPasses);

    {
        auto sceneData = vke_common::AssetManager::LoadSceneFile(vke_common::Paths::Project(vke_common::PathFromUTF8(gameConfig->defaultScenePath)));
        VKE_FATAL_IF(!sceneData, "Cannot read scene: {}", sceneData.error())
        auto prepared = vke_common::AssetManager::PrepareSceneData(*sceneData);
        VKE_FATAL_IF(!prepared, "Cannot prepare scene: {}", prepared.error())
        auto result = vke_common::SceneManager::Instantiate(*sceneData);
        VKE_FATAL_IF(!result, "Cannot instantiate scene: {}", result.error())
    }

    glfwSetFramebufferSizeCallback(window, vke_common::Engine::OnWindowResize);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (!engine->Update())
            glfwSetWindowShouldClose(vke_render::RenderEnvironment::GetInstance()->window, GLFW_TRUE);
    }
    vke_common::Engine::WaitIdle();
    vke_common::Engine::Dispose();
    vke_common::GameConfig::Dispose();

    return 0;
}
