#pragma once
#include <SixEngine.h>
// ★ SMeshLoader 不在 SixEngine.h 的公开面里(引擎内部只有 Model.cpp / Mesh.cpp 用它),
//   所以这里必须自己 include —— 不能靠 "某个总头文件恰好先 include 了它"。
#include <Core/Render/MeshLoader.h>
#include <chrono>
#include <cmath>
#include <iostream>

// ★ 1000 个 teapot 的压力测试。
//
//   测什么:
//     ① 渲染   —— 1000 个 SRenderRes = 1000 次 draw call(Renderer 没有 instancing)
//     ② ECS    —— 1000 个 entity 的 Init / Update(FilterRecursive 遍历 + Program 调度)
//     ③ 物理   —— 1000 个刚体在 Bullet 里的 broadphase / narrowphase / solver 开销
//
//   关键设计:
//     - 几何只 load 一次, 1000 个 entity 【共享同一个 shared_ptr<SMesh>/<SMaterial>】
//       -> SMesh 只上传一次 GPU, 内存也只有一份; 但每个 entity 仍是一次 draw call。
//     - withPhysics=false -> 纯渲染压力测试(茶壶静态排成网格)
//     - withPhysics=true  -> 额外加一块【静态碰撞体】地板(不渲染),
//                            并给茶壶挂 SRigidBody + SBoxCollider。
//                            ★ 1000 个动态刚体 + CCD 会非常慢, 建议先试 100~200 个。
//
//   用法(Sandbox/Game.cpp):
//       #include "TeapotStress.h"
//       ...
//       Six::STeapotStressOptions opt;
//       opt.count = 1000;
//       opt.withPhysics = false;
//       auto stats = Six::BuildTeapotStress(m_scene, opt);

namespace Six {

	struct STeapotStressOptions {
		int count = 1000;             // 茶壶个数
		bool withPhysics = false;     // 是否挂刚体/碰撞体
		float spacing = 0.5f;         // 网格间距(米)
		float teapotScale = 0.1f;     // 茶壶缩放(跟 teapot.sixasset.json 的 scaleFactor 一致)
		int gridSide = 0;             // 网格边长; 0 = 自动 ceil(sqrt(count))
		bool addFloor = true;         // withPhysics 时加一块静态碰撞体地板
	};

	struct STeapotStressStats {
		int count = 0;
		int gridSide = 0;
		int withPhysics = 0;
		double buildMs = 0.0;         // 建 1000 个 entity 花了多久
	};

	// ★ 建 N 个 teapot。返回统计。
	inline STeapotStressStats BuildTeapotStress(SEntity* scene, const STeapotStressOptions& opt) {
		STeapotStressStats stats;
		if (!scene || opt.count <= 0) return stats;

		// ---- ① 几何 + 材质: 只建一次, 全部 entity 共享 ----
		//   "#Mesh/teapot.obj" -> <EngineDllDir>/builtins/Mesh/teapot.obj
		//   (SPath 的 "#" 前缀 = 引擎内置资源, "//" = 项目 assets/)
		auto mesh = SMeshLoader::Load(SPath("#Mesh/teapot.obj"), false, opt.teapotScale);
		if (!mesh) {
			std::cerr << "[Stress] teapot.obj 加载失败"
				<< "(#Mesh/ -> <EngineDllDir>/builtins/Mesh/)" << std::endl;
			return stats;
		}
		auto shader = std::shared_ptr<SShader>(SShader::Create(
			(SGetEngineDllDir() / "builtins" / "Shader" / "DefaultShader.vert").string(),
			(SGetEngineDllDir() / "builtins" / "Shader" / "DefaultShader.frag").string()));
		if (!shader) {
			std::cerr << "[Stress] shader 创建失败" << std::endl;
			return stats;
		}
		auto mat = SMaterial::MakeDefault(shader);
		if (!mat) {
			std::cerr << "[Stress] 材质创建失败" << std::endl;
			return stats;
		}

		// ---- ② 网格布局 ----
		int side = opt.gridSide;
		if (side <= 0) {
			side = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(opt.count))));
			if (side < 1) side = 1;
		}
		// 整个网格居中: 第一格在 -origin 处
		const float originX = -0.5f * (side - 1) * opt.spacing;

		// ★ teapot.obj 的【实测顶点范围】(脚本量的, 不是估的):
		//     x: [-3.000, 3.434]  size = 6.434
		//     y: [ 0.000, 3.150]  size = 3.150   <-- 原点在【底面】, 往上长
		//     z: [-2.000, 2.000]  size = 4.000
		//   所以缩放后: 0.6434 x 0.3150 x 0.4000 (scale=0.1),
		//   跟 Editor/assets/scene1.sixassets.json 里那个 Teapot 的
		//   halfExtents [0.643, 0.315, 0.400] 完全一致。
		const glm::vec3 kTeapotRawSize(6.434f, 3.150f, 4.000f);
		// ★ 碰撞盒是【居中】的, 而茶壶几何从底面往上长 -> 盒心比几何中心低半个身高,
		//   所以要把偏移写进 collider 的 origin。
		//   ★ 但 S_BulletPhysicsAPI::CreateCollider 目前【不读 desc.origin】
		//     (只用 shape + halfExtents), 所以这个偏移现在还不会生效,
		//     茶壶落地后会浮起半个身高(0.1575m)。等 origin 接上 btCompoundShape 就自动对了。
		const glm::vec3 kTeapotBoxOffset(0.0f, 0.5f * kTeapotRawSize.y * opt.teapotScale, 0.0f);

		const auto t0 = std::chrono::steady_clock::now();

		// ---- ③ 地板: 只有碰撞体, 不渲染(省一次 draw call) ----
		//   ★ 只有 SBoxCollider 没有 SRigidBody -> 物理系统会走"静态碰撞体"那条路
		//     (mass=0 / isStatic=true), 相当于 Unity 的 Static Collider。
		if (opt.withPhysics && opt.addFloor) {
			auto* floor = scene->CreateChild("StressFloor");
			auto* ft = floor->CreateComponent<STransform>();
			// ★ 地板【顶面】在 y = 0: 茶壶的 transform 在 y=0, 而 teapot.obj 的原点在底面,
			//   所以茶壶底面正好落在地板顶面上。
			ft->position = glm::vec3(0.0f, -0.5f * 1.0f, 0.0f);
			auto* fc = floor->CreateComponent<SBoxCollider>();
			// ★ SBoxCollider::halfExtents 存的是【全尺寸】(见 Collider.h 的注释)
			const float span = static_cast<float>(side) * opt.spacing + 4.0f;
			fc->halfExtents = glm::vec3(span, 1.0f, span);
		}

		// ---- ④ N 个茶壶 ----
		for (int i = 0; i < opt.count; ++i) {
			const int gx = i % side;
			const int gz = i / side;

			auto* e = scene->CreateChild("Teapot " + std::to_string(i));
			auto* tr = e->CreateComponent<STransform>();
			tr->position = glm::vec3(originX + gx * opt.spacing, 0.0f, originX + gz * opt.spacing);
			// rotation 用显式的单位四元数, 不要用 glm::quat() —— 那是零长度四元数
			tr->rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
			tr->scale = glm::vec3(1.0f);

			// ★ 共享同一份 mesh/material -> 只上传一次 GPU
			e->CreateComponent<SRenderRes>(mesh, mat);

			if (opt.withPhysics) {
				auto* col = e->CreateComponent<SBoxCollider>();
				// ★ halfExtents 存【全尺寸】(Collider.h 有注释), 建 Bullet 时才 *0.5f
				col->halfExtents = kTeapotRawSize * opt.teapotScale;
				col->origin = kTeapotBoxOffset;

				auto* rb = e->CreateComponent<SRigidBody>();
				rb->mass = 0.1f;
				rb->isStatic = false;
				rb->friction = 0.5f;
			}
		}

		const auto t1 = std::chrono::steady_clock::now();

		stats.count = opt.count;
		stats.gridSide = side;
		stats.withPhysics = opt.withPhysics ? opt.count : 0;
		stats.buildMs = std::chrono::duration<double, std::milli>(t1 - t0).count();

		std::cout << "[Stress] " << stats.count << " 个 teapot"
			<< "  网格 " << side << "x" << side
			<< "  间距 " << opt.spacing << "m"
			<< "  物理体 " << stats.withPhysics
			<< "  建场景耗时 " << stats.buildMs << " ms"
			<< std::endl;
		if (opt.withPhysics && opt.count > 200) {
			std::cout << "[Stress] ★ " << opt.count
				<< " 个动态刚体 + CCD 会非常慢, 建议先试 100~200 个" << std::endl;
		}
		return stats;
	}

	// ★ 把相机拉到能看全整个网格的位置。
	//   相机朝局部 -Z 看(OpenGL 约定), 俯视靠绕 X 轴负向旋转。
	inline void SetupStressCamera(SEntity* scene, const STeapotStressOptions& opt) {
		if (!scene) return;
		int side = opt.gridSide;
		if (side <= 0) side = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(opt.count))));
		const float span = static_cast<float>(side) * opt.spacing;

		for (auto* e : scene->GetChildren()) {
			auto* cam = e->GetComponent<SCamera>();
			if (!cam || !cam->is_main) continue;
			auto* tr = e->GetComponent<STransform>();
			if (!tr) continue;
			// 退到网格外面 + 抬起来俯视
			tr->position = glm::vec3(0.0f, span * 0.75f, span * 1.4f);
			tr->rotation = glm::radians(glm::vec3(-28.0f, 0.0f, 0.0f));
			return;
		}
	}
}
