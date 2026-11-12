#pragma once
#include "spch.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Six {
	struct SIXAPI SMoveCommand {
		glm::vec3 deltaPos = glm::vec3(0.f);
		glm::quat deltaRot = glm::quat(1.f, 0.f, 0.f, 0.f);
	};
	class SIXAPI SPhysicsAPI {
	public:
		enum class SPhysicsBackendAPI {
			Bullet,
			Jolt,
			Box3d
		};
		virtual ~SPhysicsAPI() = default;
		virtual bool Init() = 0;
		virtual void Step(float deltatime) = 0;
		virtual void Shutdown() = 0;
		static SPhysicsBackendAPI GetBackendAPI() { return s_backend; }
		static void SetBackendAPI(SPhysicsBackendAPI api) { s_backend = api; }
		static SPhysicsAPI* Create();
	private:
		static SPhysicsBackendAPI s_backend;

	};
}