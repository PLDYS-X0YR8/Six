#include "Game.h"
#include "MyProgram.h"   // 读 *.sixconf.json 的窗口参数
#include "TeapotStress.h" // ★ 1000 个 teapot 的压力测试
#include <random>
#include <glm/gtc/quaternion.hpp>

// ★ 压力测试开关
//   SIX_TEAPOT_STRESS_COUNT   = 0 -> 关掉, 回到原来的方形场景
//                            > 0 -> 建 N 个 teapot
//   SIX_TEAPOT_STRESS_PHYSICS = 1 -> 每个茶壶都挂刚体+碰撞体
//                            (1000 个动态刚体 + CCD 会非常慢, 建议先试 100~200)
#ifndef SIX_TEAPOT_STRESS_COUNT
#define SIX_TEAPOT_STRESS_COUNT 1000
#endif
#ifndef SIX_TEAPOT_STRESS_PHYSICS
#define SIX_TEAPOT_STRESS_PHYSICS 0
#endif

void Game::OnUpdate() {
    m_scene->Update();
    // 窗口归 SApplication 所有, 这里只借用
    if (auto* win = GetWindow()) win->OnUpdate();
}

bool Game::OnInit() {
    bool ok = true;
    const std::string entry = Six::SGetProject()->GetEntryPoint();
    // 窗口由 SApplication 创建并拥有(尺寸/标题走项目配置), Renderer 只借用
    if (!CreateMainWindow()) return false;
    auto layout = Six::SVertexLayout();
    layout.elements.push_back({ 0, 3, 0x1406, 0 });                     // pos @ offset 0
    layout.elements.push_back({ 1, 2, 0x1406, 3*sizeof(float) });       // uv @ offset 12
    layout.elements.push_back({ 2, 3, 0x1406, 5*sizeof(float) });       // normal @ offset 20
    layout.stride = 8 * sizeof(float);
    // shared_ptr: resource ownership moves to SRenderRes, material/mesh may be shared by several entities
    auto shader = std::shared_ptr<Six::SShader>(Six::SShader::Create((Six::SGetEngineDllDir()/"builtins"/"Shader"/"DefaultShader.vert").string(), (Six::SGetEngineDllDir()/"builtins"/"Shader"/"DefaultShader.frag").string()));
    auto mesh = std::shared_ptr<Six::SMesh>(Six::SMesh::Create(layout, m_vertices, m_indices));
	auto mat = Six::SMaterial::MakeDefault(shader);
    // 场景名直接用 proj 的 "Entry Point"(proj 里写什么就是什么, 不做回退兜底)
    m_scene = Six::SEntity::Create(entry,Six::SEntityType::Scene);
    // 场景要先挂到 root 并设为 active,基类 SApplication::OnInit() 会去 Init 它
    AddSceneToRoot(m_scene);
    SetActiveScene(entry);
    m_scene->CreateSystem<Six::SProcessClose>();
    auto square = m_scene->CreateChild("Square");
    auto camera = m_scene->CreateChild("Main Camera");
    auto light  = m_scene->CreateChild("Sun");
    {
        auto dirLight = light->CreateComponent<Six::SDirLight>();
        dirLight->color = glm::vec3(1.f, 1.f, 1.f);
        dirLight->intensity = 5.f;
        auto transform = light->CreateComponent<Six::STransform>();
        transform->position = {1.f,1.f,1.f};
        // ★ 方向光方向 = 实体 Transform 的 forward(-Z 轴)
        //   旧版是 SDirLight::dir, 该字段 0.0.7 已移除, 渲染侧改读 GetForward()
        //   注意: glm::quatLookAt 的 direction 必须先 normalize(它内部不归一化)
        transform->rotation = glm::quatLookAt(
            glm::normalize(glm::vec3(0.5f, 0.8f, 0.5f)),
            glm::vec3(0.f, 1.f, 0.f));
    }
    {
        auto transform = square->CreateComponent<Six::STransform>();
        transform->position = glm::vec3(0.0f, 0.0f, 0.0f);
        square->CreateComponent<Six::SRenderRes>(mesh,mat);
        square->CreateProgram<MyProgram>();
    }
    {
        auto transform = camera->CreateComponent<Six::STransform>();
        // 相机现在朝局部 -Z 看(OpenGL 约定), 所以要站在 +Z 侧才能看到原点的方块
        transform->position = glm::vec3(0.0f, 0.0f, 3.0f);
        transform->rotation = glm::radians(glm::vec3(0.f, 0.f, -1.f));
        auto camcom = camera->CreateComponent<Six::SCamera>();
        camcom->is_main = true;
    }
#if SIX_TEAPOT_STRESS_COUNT > 0
	// ★ 压力测试: N 个 teapot 【共享同一份几何/材质】(只上传一次 GPU)
	{
		Six::STeapotStressOptions opt;
		opt.count = SIX_TEAPOT_STRESS_COUNT;
		opt.withPhysics = (SIX_TEAPOT_STRESS_PHYSICS != 0);
		opt.spacing = 0.5f;
		opt.teapotScale = 0.1f;
		Six::BuildTeapotStress(m_scene, opt);
		// 相机要退到网格外面才看得全
		Six::SetupStressCamera(m_scene, opt);
	}
#else
	std::mt19937 rng(static_cast<unsigned int>(std::random_device{}()));
	std::uniform_real_distribution<float> distXY(-6.0f, 6.0f);
	std::uniform_real_distribution<float> distZ(-12.0f, 0.0f);
	std::uniform_real_distribution<float> distRot(-180.0f, 180.0f);
	for (int i = 0;i < 10;i++) {
		auto entity = m_scene->CreateChild("Child " + std::to_string(i));
		auto transform = entity->CreateComponent<Six::STransform>();
		// z 范围全在相机(0,0,3)前方 —— 相机朝 -Z 看, z>3 的会在背后看不见
		transform->position = glm::vec3(distXY(rng), distXY(rng), distZ(rng));
		// rotation 是 glm::quat, 这里用欧拉角给随机朝向:
		//   glm::quat 有个单参构造 qua(vec3 eulerAngles), 单位是【弧度】(pitch/yaw/roll)
		transform->rotation = glm::radians(glm::vec3(distRot(rng), distRot(rng), distRot(rng)));
		entity->CreateComponent<Six::SRenderRes>(mesh,mat);
	}
#endif
	m_scene->CreateSystem<Six::SRenderSystem>();
#if SIX_TEAPOT_STRESS_PHYSICS
	// ★ Sandbox 默认【不建】物理系统, 没有 SPhysicsSystem 就没人 step Bullet,
	//   刚体会永远静止。要跑物理压力测试必须显式建一个。
	m_scene->CreateSystem<Six::SPhysicsSystem>();
#endif
	// ★ 环境光: 没有它 uAmbient.* 从来没被 SetUniform -> 默认全 0
	//   -> 未受光的面是【纯黑】而不是环境光的灰。
	m_scene->CreateSystem<Six::SEnvironment>()->SetIntensity(3);
	// 基类 OnInit 负责 m_activeScene->Init(),这里不要再手动 Init,否则会 Init 两次
	ok &= Six::SApplication::OnInit();
    return ok;
}

void Game::OnShutdown() {
	// 窗口由 ~SApplication 统一销毁, 这里不再自己关
	m_scene->End();
	m_scene->Delete();
}

bool Game::ShouldClose() {
	auto* win = GetWindow();
	return (win && win->ShouldClose()) || !m_running;
}
