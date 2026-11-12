#include "spch.h"
#include "Core/Scene/ECS/PhysicsSystem.h"
#include "Core/AppContext.h"
#include "Core/Timer.h"

namespace Six {
	bool SPhysicsSystem::Init() {
		return SPhysics::Get().Init();
	}
	void SPhysicsSystem::Update() {
		SPhysics::Get().Update(SGetTimer()->deltatime);
	}
	void SPhysicsSystem::End() {
		SPhysics::Get().Shutdown();
	}
}
