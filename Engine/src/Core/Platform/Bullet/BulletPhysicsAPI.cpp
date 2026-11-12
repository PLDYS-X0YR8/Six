#include "spch.h"
#include "BulletPhysicsAPI.h"
#include <btBulletDynamicsCommon.h>
namespace Six {
	bool S_BulletPhysicsAPI::Init() {
		m_broadphase = std::make_unique<btDbvtBroadphase>();
		m_collisionConfig = std::make_unique<btDefaultCollisionConfiguration>();
		m_dispatcher = std::make_unique<btCollisionDispatcher>(m_collisionConfig.get());
		m_solver = std::make_unique<btSequentialImpulseConstraintSolver>();
		m_dynamicsWorld = std::make_unique<btDiscreteDynamicsWorld>(m_dispatcher.get(), m_broadphase.get(),m_solver.get(), m_collisionConfig.get());
		m_dynamicsWorld->setGravity({0.0f, -9.81f, 0.0f});
		btCollisionShape* boxShape = new btBoxShape(btVector3(0.5f, 0.5f, 0.5f));
		btVector3 localInertia(0, 0, 0);
		boxShape->calculateLocalInertia(1.0f, localInertia);
		btRigidBody::btRigidBodyConstructionInfo rigidBodyCI{
			1.f,
			nullptr,
			boxShape,
			localInertia
		};
		m_rigidBody = std::make_unique<btRigidBody>(rigidBodyCI);
		btTransform startTransform;
		startTransform.setIdentity();
		startTransform.setOrigin(btVector3(0.0f, 10.0f, 0.0f));
		m_rigidBody->setWorldTransform(startTransform);
		m_dynamicsWorld->addRigidBody(m_rigidBody.get());
		return true;
	}

	void S_BulletPhysicsAPI::Step(float deltatime) {
		if (m_dynamicsWorld) {
			m_dynamicsWorld->stepSimulation(deltatime);
			if (m_rigidBody) {
				btTransform trans = m_rigidBody->getWorldTransform();
				btVector3 pos = trans.getOrigin();
				std::cout << "Box Y: " << pos.y() << std::endl;
			}
		}
	}

	void S_BulletPhysicsAPI::Shutdown() {
		m_dynamicsWorld.reset();
		m_solver.reset();
		m_dispatcher.reset();
		m_broadphase.reset();
		m_collisionConfig.reset();
	}

	// ★ 构造/析构定义放在这里 —— 这个文件 include 了 btBulletDynamicsCommon.h,
	//   Bullet 类型在这里才是完整的(头文件里只有前向声明)
	S_BulletPhysicsAPI::S_BulletPhysicsAPI() = default;
	S_BulletPhysicsAPI::~S_BulletPhysicsAPI() = default;
}