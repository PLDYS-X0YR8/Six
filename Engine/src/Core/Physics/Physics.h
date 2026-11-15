#pragma once
#include "spch.h"
#include "PhysicsAPI.h"

namespace Six {
	class SIXAPI SPhysics {
	public:
		static SPhysics& Get() {
			static SPhysics p;
			return p;
		}
		bool Init();
		void Update(float deltatime);
		void Shutdown();
		SBodyID CreateBody(const glm::vec3& pos, const glm::vec3& size, float mass, bool isStatic, float friction);
		SMoveCommand GetBodyDelta(SBodyID id);
		void GetBodyTransform(SBodyID id, glm::vec3& pos, glm::quat& rot);
		void SetBodyTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity);
		void SetBodyAngularVelocity(SBodyID id, const glm::vec3& angVel);
		void SetBodyLinearVelocity(SBodyID id, const glm::vec3& linVel);
	private:
		std::unique_ptr<SPhysicsAPI> m_physicsApi;
	};
}