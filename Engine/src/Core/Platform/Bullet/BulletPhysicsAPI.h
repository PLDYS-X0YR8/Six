#pragma once
#include "../../Physics/PhysicsAPI.h"

class btDiscreteDynamicsWorld;
class btBroadphaseInterface;
class btDispatcher;
class btCollisionConfiguration;
class btSequentialImpulseConstraintSolver;
class btRigidBody;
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
	private:
		std::unique_ptr<btDiscreteDynamicsWorld> m_dynamicsWorld;
		std::unique_ptr<btBroadphaseInterface> m_broadphase;
		std::unique_ptr<btDispatcher> m_dispatcher;
		std::unique_ptr<btCollisionConfiguration> m_collisionConfig;
		std::unique_ptr<btSequentialImpulseConstraintSolver> m_solver;
		std::unique_ptr<btRigidBody> m_rigidBody;
	};
}