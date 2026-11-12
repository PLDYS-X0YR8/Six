#include "spch.h"
#include "Physics.h"

namespace Six {
	bool SPhysics::Init() {
		m_physicsApi.reset(SPhysicsAPI::Create());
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
}