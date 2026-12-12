#pragma once
#include "sixcore.h"
#include "../../System.h"
#include "Core/Physics/Physics.h"
#include "Core/Scene/ECS/component/Collider.h"
#include "Core/Scene/ECS/component/RigidBody.h"

namespace Six {
	class SIXAPI SPhysicsSystem : public SSystem,public SDirtyBase {
		SIX_SYSTEM(SPhysicsSystem)
	public:
		SPhysicsSystem() = default;
		virtual ~SPhysicsSystem() = default;
		SPhysicsSystem(const SPhysicsSystem&) = delete;
		SPhysicsSystem& operator=(const SPhysicsSystem&) = delete;
		SPhysicsSystem(SPhysicsSystem&&) = default;
		SPhysicsSystem& operator=(SPhysicsSystem&&) = default;
		virtual bool Init() override;
		virtual void Update() override;
		virtual void End() override;
		virtual void OnEvent(SEvent& e) override;
		virtual void CheckDirty();
		static void RegisterReflection() {
			SIX_REGISTER_PROPERTY(SPhysicsSystem, gravity, SReflectionType::Vec3);
		}
		virtual void SetGravity(glm::vec3 g) { gravity = g; SPhysics::Get().SetGravity(gravity); MarkDirty(); }
		virtual glm::vec3 GetGravity() { return gravity; }
	private:
		// ★ is_trigger 变了 -> 拆掉旧的 body/trigger 按新类型重建
		void RebuildColliderObject(SEntity* entity, SColliderComponent* coll);
		void MakeScene();
		// ★ 清掉【本场景】在 Bullet 世界里的所有物理对象(body/trigger/collider),
		//   并把组件上的 ID 归零。场景切换时用: 物理世界是进程级单例,
		//   同一时刻只该有一个场景的物理在里面。
		void ClearScene();
		std::vector<SColliderComponent*> CollectColliders();
		glm::vec3 gravity = glm::vec3(0.f, -9.8f, 0.f);
	};
	// ★ System 是场景级唯一的 -> 不生成"新建实例"工厂
	SIX_REGISTER_CLASS(SPhysicsSystem)
	inline bool _reg_SPhysicsSystem = []() {
		SPhysicsSystem::RegisterReflection();
		return true;
	}();
}