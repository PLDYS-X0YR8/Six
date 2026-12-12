#include "spch.h"
#include "Physics.h"

namespace Six {
	bool SPhysics::Init() {
		// ★ 幂等: 已经有物理世界了就别重建。
		//   重建 = 整个 Bullet 世界被销毁重建 -> 所有 body/trigger/collider 连同 ID 全失效,
		//   而组件上的 ID 还在 -> 之后再也查不到对应的 body -> 物理体凭空消失。
		//   (之前每次场景 Init 都会重建世界, 所以切场景后物理就没了)
		if (!m_physicsApi) {
			m_physicsApi.reset(SPhysicsAPI::Create());
			if (!m_physicsApi) return false;
			return m_physicsApi->Init();
		}
		return true;
	}

	void SPhysics::Update(float deltatime) {
		if (m_physicsApi) {
			m_physicsApi->Step(deltatime);
		}
	}

	void SPhysics::Shutdown() {
		if (m_physicsApi) {
			m_physicsApi->Shutdown();
		}
	}

	SBodyID SPhysics::CreateBody(const glm::vec3& pos, const glm::quat& rot, SColliderID colliderShape, float mass, bool isStatic, float friction) {
		if (!m_physicsApi) return 0;
		return m_physicsApi->CreateBody(pos, rot, colliderShape, mass, isStatic, friction);
	}

	SBodyID SPhysics::CreateTrigger(const glm::vec3& pos, const glm::quat& rot, SColliderID colliderShape)
	{
		if (!m_physicsApi) return 0;
		return m_physicsApi->CreateTrigger(pos, rot, colliderShape);
	}

	SColliderID SPhysics::CreateCollider(const SColliderDesc& desc) {
		if (!m_physicsApi) return 0;
		return m_physicsApi->CreateCollider(desc);
	}

	SMoveCommand SPhysics::GetBodyDelta(SBodyID id) {
		if (!m_physicsApi) return SMoveCommand{};
		return m_physicsApi->GetBodyDelta(id);
	}

	void SPhysics::SetGravity(const glm::vec3& gravity)
	{
		if (m_physicsApi) {
			m_physicsApi->SetGravity(gravity);
		}
	}

	glm::vec3 SPhysics::GetGravity()
	{
		if (m_physicsApi) {
			return m_physicsApi->GetGravity();
		}
		return glm::vec3(0.f);
	}


	void SPhysics::GetBodyTransform(SBodyID id, glm::vec3& pos, glm::quat& rot) {
		if (!m_physicsApi) return;
		m_physicsApi->GetBodyTransform(id, pos, rot);
	}

	void SPhysics::SetBodyTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity) {
		if (!m_physicsApi) return;
		m_physicsApi->SetBodyTransform(id, pos, rot, resetVelocity);
	}

	void SPhysics::SetTriggerTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot)
	{
		if (!m_physicsApi) return;
		m_physicsApi->SetTriggerTransform(id, pos, rot);
	}

	void SPhysics::SetBodyAngularVelocity(SBodyID id, const glm::vec3& angVel) {
		if (!m_physicsApi) return;
		m_physicsApi->SetBodyAngularVelocity(id, angVel);
	}

	void SPhysics::SetBodyLinearVelocity(SBodyID id, const glm::vec3& linVel) {
		if (!m_physicsApi) return ;
		m_physicsApi->SetBodyLinearVelocity(id, linVel);
	}
	void SPhysics::PopTriggerEvents(std::vector<STriggerEvent>& out)
	{
		if (!m_physicsApi) return;
		m_physicsApi->PopTriggerEvents(out);
	}
	void* SPhysics::GetColliderFromID(SColliderID id)
	{
		if (!m_physicsApi) return nullptr;
		return m_physicsApi->GetColliderFromID(id);
	}
	void* SPhysics::GetRigidbodyFromID(SBodyID id)
	{
		if (!m_physicsApi) return nullptr;
		return m_physicsApi->GetRigidbodyFromID(id);
	}
	void* SPhysics::GetTriggerFromID(SBodyID id)
	{
		if (!m_physicsApi) return nullptr;
		return m_physicsApi->GetTriggerFromID(id);
	}

	// ★ 运行时改物理参数(编辑器实时调参)
	bool SPhysics::UpdateCollider(SColliderID id, const SColliderParams& params) {
		if (!m_physicsApi) return false;
		return m_physicsApi->UpdateCollider(id, params);
	}
	void SPhysics::RemoveBody(SBodyID id) {
		if (!m_physicsApi) return;
		m_physicsApi->RemoveBody(id);
	}
	void SPhysics::RemoveTrigger(SBodyID id) {
		if (!m_physicsApi) return;
		m_physicsApi->RemoveTrigger(id);
	}
	bool SPhysics::RemoveCollider(SColliderID id) {
		if (!m_physicsApi) return false;
		return m_physicsApi->RemoveCollider(id);
	}
	void SPhysics::SetBodyMass(SBodyID id, float mass) {
		if (!m_physicsApi) return;
		m_physicsApi->SetBodyMass(id, mass);
	}
	void SPhysics::SetBodyFriction(SBodyID id, float friction) {
		if (!m_physicsApi) return;
		m_physicsApi->SetBodyFriction(id, friction);
	}
	void SPhysics::SetBodyStatic(SBodyID id, bool isStatic, float mass) {
		if (!m_physicsApi) return;
		m_physicsApi->SetBodyStatic(id, isStatic, mass);
	}
}