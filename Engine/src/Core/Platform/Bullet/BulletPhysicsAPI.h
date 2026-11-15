#pragma once
#include "../../Physics/PhysicsAPI.h"

class btDiscreteDynamicsWorld;
class btBroadphaseInterface;
class btDispatcher;
class btCollisionConfiguration;
class btSequentialImpulseConstraintSolver;
class btRigidBody;
class btCollisionShape;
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
		virtual SBodyID CreateBody(const glm::vec3& pos, const glm::vec3& size, float mass, bool isStatic, float friction) override;
		virtual SMoveCommand GetBodyDelta(SBodyID id) override;
		virtual void GetBodyTransform(SBodyID id, glm::vec3& pos, glm::quat& rot) override;
		virtual void SetBodyTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity) override;
		virtual void SetBodyAngularVelocity(SBodyID id, const glm::vec3& angVel) override;
		virtual void SetBodyLinearVelocity(SBodyID id, const glm::vec3& linVel) override;
	private:
		std::unique_ptr<btDiscreteDynamicsWorld> m_dynamicsWorld;
		std::unique_ptr<btBroadphaseInterface> m_broadphase;
		std::unique_ptr<btDispatcher> m_dispatcher;
		std::unique_ptr<btCollisionConfiguration> m_collisionConfig;
		std::unique_ptr<btSequentialImpulseConstraintSolver> m_solver;
		// ★ m_shapes 必须声明在 m_bodies 【之前】:
		//   成员是逆序析构的, 刚体析构时还握着 shape 的指针,
		//   shape 要是先被 delete 掉, 就是 use-after-free
		std::vector<std::unique_ptr<btCollisionShape>> m_shapes;
		std::unordered_map<SBodyID, std::unique_ptr<btRigidBody>> m_bodies;
		// ★ 增量基准: 上一次取走增量时的位姿。
		//   当前位姿 - 基准 = 这一帧刚体移动了多少(位移 + 相对旋转)。
		std::unordered_map<SBodyID, glm::vec3> m_prevPos;
		std::unordered_map<SBodyID, glm::quat> m_prevRot;
		SBodyID m_nextId = 1;
	};
}