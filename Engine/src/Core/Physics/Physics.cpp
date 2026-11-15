#include "spch.h"
#include "Physics.h"

namespace Six {
	bool SPhysics::Init() {
		m_physicsApi.reset(SPhysicsAPI::Create());
		if (!m_physicsApi) return false;
		return m_physicsApi->Init();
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

	SBodyID SPhysics::CreateBody(const glm::vec3& pos, const glm::vec3& size, float mass, bool isStatic, float friction) {
		if (!m_physicsApi) return 0;
		return m_physicsApi->CreateBody(pos, size, mass, isStatic, friction);
	}

	SMoveCommand SPhysics::GetBodyDelta(SBodyID id) {
		if (!m_physicsApi) return SMoveCommand{};
		return m_physicsApi->GetBodyDelta(id);
	}

	void SPhysics::GetBodyTransform(SBodyID id, glm::vec3& pos, glm::quat& rot) {
		if (!m_physicsApi) return;
		m_physicsApi->GetBodyTransform(id, pos, rot);
	}

	void SPhysics::SetBodyTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity) {
		if (!m_physicsApi) return;
		m_physicsApi->SetBodyTransform(id, pos, rot, resetVelocity);
	}

	void SPhysics::SetBodyAngularVelocity(SBodyID id, const glm::vec3& angVel) {
		if (!m_physicsApi) return;
		m_physicsApi->SetBodyAngularVelocity(id, angVel);
	}

	void SPhysics::SetBodyLinearVelocity(SBodyID id, const glm::vec3& linVel) {
		if (!m_physicsApi) return;
		m_physicsApi->SetBodyLinearVelocity(id, linVel);
	}
}