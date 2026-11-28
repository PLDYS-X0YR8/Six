#pragma once
#include "../../Physics/PhysicsAPI.h"
#include <BulletCollision/CollisionDispatch/btGhostObject.h>

class btDiscreteDynamicsWorld;
class btBroadphaseInterface;
class btDispatcher;
class btCollisionConfiguration;
class btSequentialImpulseConstraintSolver;
class btRigidBody;
class btCollisionShape;
class btGhostObject;
class btGhostPairCallback;
namespace Six {
	class S_BulletPhysicsAPI : public SPhysicsAPI {
	public:
		// ★ 构造/析构都必须放到 .cpp 定义:
		//   类内写 = default 会让默认构造函数在【每个 include 它的 TU】里实例化,
		//   它的异常清理路径要销毁 unique_ptr<btRigidBody> ——
		//   而这个头里 btRigidBody 只有前向声明
		//   -> "can't delete an incomplete type"(C2027 + C2338)
		S_BulletPhysicsAPI();
		virtual ~S_BulletPhysicsAPI() override;
		virtual bool Init() override;
		virtual void Step(float deltatime) override ;
		virtual void Shutdown() override;
		virtual SBodyID CreateBody(const glm::vec3& pos, const glm::quat& rot, SColliderID colliderShape, float mass, bool isStatic, float friction) override;
		virtual SBodyID CreateTrigger(const glm::vec3& pos, const glm::quat& rot, SColliderID colliderShape) override;
		virtual SColliderID CreateCollider(const SColliderDesc& cdesc) override;
		virtual SMoveCommand GetBodyDelta(SBodyID id) override;
		virtual void GetBodyTransform(SBodyID id, glm::vec3& pos, glm::quat& rot) override;
		virtual void SetBodyTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity) override;
		virtual void SetTriggerTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot) override;
		virtual void SetBodyAngularVelocity(SBodyID id, const glm::vec3& angVel) override;
		virtual void SetBodyLinearVelocity(SBodyID id, const glm::vec3& linVel) override;
		virtual void PopTriggerEvents(std::vector<STriggerEvent>& out) override;
		virtual void* GetColliderFromID(SColliderID id) override;
		virtual void* GetRigidbodyFromID(SBodyID id) override;
		virtual void* GetTriggerFromID(SBodyID id) override;
	private:
		std::unique_ptr<btDiscreteDynamicsWorld> m_dynamicsWorld;
		std::unique_ptr<btBroadphaseInterface> m_broadphase;
		std::unique_ptr<btDispatcher> m_dispatcher;
		std::unique_ptr<btCollisionConfiguration> m_collisionConfig;
		std::unique_ptr<btSequentialImpulseConstraintSolver> m_solver;
		std::unordered_map<SBodyID, std::unique_ptr<btRigidBody>> m_bodies;
		std::unordered_map<SColliderID, std::unique_ptr<btCollisionShape>> m_colliders;
		std::unordered_map<SBodyID, std::unique_ptr<btGhostObject>> m_triggers;
		std::unordered_map<SBodyID, glm::vec3> m_prevPos;
		std::unordered_map<SBodyID, glm::quat> m_prevRot;
		std::unordered_map<btCollisionObject*, SColliderID> m_objectCollider;    // ★ object -> 它的 collider id
		std::unordered_map<SColliderID, SBodyID>         m_triggerByCollider; // ★ collider id -> trigger
		std::unordered_map<SBodyID, std::set<SColliderID>> m_triggerPrevOverlap; // ★ 上一帧重叠集(diff 基准)
		btGhostPairCallback                                    m_ghostPairCallback;
		SBodyID m_bodyNextId = 1;
		SColliderID m_colliderNextId = 1;
	};
}