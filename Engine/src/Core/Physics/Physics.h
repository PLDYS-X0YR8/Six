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
		SBodyID CreateBody(const glm::vec3& pos, const glm::quat& rot, SColliderID colliderShape, float mass, bool isStatic, float friction);
		SBodyID CreateTrigger(const glm::vec3& pos, const glm::quat& rot, SColliderID colliderShape);
		SColliderID CreateCollider(const SColliderDesc& desc);
		SMoveCommand GetBodyDelta(SBodyID id);
		void SetGravity(const glm::vec3& gravity);
		glm::vec3 GetGravity();
		void GetBodyTransform(SBodyID id, glm::vec3& pos, glm::quat& rot);
		void SetBodyTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity);
		void SetTriggerTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot);
		void SetBodyAngularVelocity(SBodyID id, const glm::vec3& angVel);
		void SetBodyLinearVelocity(SBodyID id, const glm::vec3& linVel);
		void PopTriggerEvents(std::vector<STriggerEvent>& out);
		void* GetColliderFromID(SColliderID id);
		void* GetRigidbodyFromID(SBodyID id);
		void* GetTriggerFromID(SBodyID id);
		// ★ 运行时改物理参数(编辑器实时调参)
		bool UpdateCollider(SColliderID id, const SColliderParams& params);
		void RemoveBody(SBodyID id);
		void RemoveTrigger(SBodyID id);
		bool RemoveCollider(SColliderID id);
		void SetBodyMass(SBodyID id, float mass);
		void SetBodyFriction(SBodyID id, float friction);
		void SetBodyStatic(SBodyID id, bool isStatic, float mass);
	private:
		std::unique_ptr<SPhysicsAPI> m_physicsApi;
	};
}