#include "spch.h"
#include "BulletPhysicsAPI.h"
#include <btBulletDynamicsCommon.h>
// ★ btBulletDynamicsCommon.h 里【不含】 btGhostObject.h,
//   而 m_triggers 存的是 unique_ptr<btGhostObject> ——
//   删除器需要完整类型, 否则报 C2027 + C2338(不能 delete 不完整类型)。
#include <BulletCollision/CollisionDispatch/btGhostObject.h>
namespace Six {
	bool S_BulletPhysicsAPI::Init() {
		m_broadphase = std::make_unique<btDbvtBroadphase>();
		m_collisionConfig = std::make_unique<btDefaultCollisionConfiguration>();
		m_dispatcher = std::make_unique<btCollisionDispatcher>(m_collisionConfig.get());
		m_solver = std::make_unique<btSequentialImpulseConstraintSolver>();
		m_dynamicsWorld = std::make_unique<btDiscreteDynamicsWorld>(m_dispatcher.get(), m_broadphase.get(),m_solver.get(), m_collisionConfig.get());
		m_dynamicsWorld->setGravity({0.0f, -9.81f, 0.0f});
		m_dynamicsWorld->getPairCache()->setInternalGhostPairCallback(&m_ghostPairCallback);
		return true;
	}

	void S_BulletPhysicsAPI::Step(float deltatime) {
		if (m_dynamicsWorld) {
			m_dynamicsWorld->stepSimulation(deltatime,10,0.0166666666666f);
		}
	}

	void S_BulletPhysicsAPI::Shutdown() {
		// ★ 清理顺序不能乱: 先销毁物理世界, 再删刚体, 最后删形状 ——
		//   world 析构时会遍历 rigidbody 列表, 反过来的话
		//   就是在访问已经 delete 掉的刚体 -> 退出时访问违例(0xC0000005)
		m_dynamicsWorld.reset();
		m_bodies.clear();
		m_triggers.clear();
		m_colliders.clear();
		m_solver.reset();
		m_dispatcher.reset();
		m_broadphase.reset();
		m_collisionConfig.reset();
	}

	SBodyID S_BulletPhysicsAPI::CreateBody(const glm::vec3& pos, const glm::quat& rot, SColliderID colliderShape, float mass, bool isStatic, float friction) {
		// ★ 必须用 find, 不能用 operator[]:
		//   operator[] 找不到 key 会【顺手插入一个空的 unique_ptr】-> 下一行 coll-> 就是空指针解引用
		auto it = m_colliders.find(colliderShape);
		if (it == m_colliders.end() || !it->second) {
			std::cerr << "[Physics] CreateBody: invalid collider id " << colliderShape << std::endl;
			return 0;
		}
		btCollisionShape* shape = it->second.get();

		btVector3 localInertia(0, 0, 0);
		if (!isStatic) shape->calculateLocalInertia(mass, localInertia);

		btRigidBody::btRigidBodyConstructionInfo rigidBodyCI(isStatic ? 0.0f : mass, nullptr, shape, localInertia);
		auto newRigidBody = std::make_unique<btRigidBody>(rigidBodyCI);
		// ★ friction 从 ECS 传进来。以前这里硬编码 1.f ->
		//   SRigidBody::friction(Inspector 可调)完全没生效,
		//   而"落地后还能维持自转"恰恰要求 friction 接近 0。
		newRigidBody->setFriction(friction);

		btTransform startTransform;
		startTransform.setIdentity();
		startTransform.setOrigin(btVector3(pos.x, pos.y, pos.z));
		// ★ rotation 以前【完全没用】-> 刚体旋转永远是单位四元数,
		//   而 m_prevRot 记的是 rot -> 第一帧会算出一个假的旋转增量。
		// ★ btQuaternion 的构造顺序是 (x, y, z, w), 跟 glm::quat 的 (w, x, y, z) 正好相反
		btQuaternion q(rot.x, rot.y, rot.z, rot.w);
		if (q.length2() > 1e-8f) {
			q.normalize();
		}
		else {
			q = btQuaternion(0, 0, 0, 1);   // 退化四元数 -> 当单位四元数
		}
		startTransform.setRotation(q);
		newRigidBody->setWorldTransform(startTransform);

		if (!isStatic) {
			newRigidBody->setCcdMotionThreshold(0.1f);
			newRigidBody->setCcdSweptSphereRadius(0.1f);
		}

		m_dynamicsWorld->addRigidBody(newRigidBody.get());
		m_objectCollider[newRigidBody.get()] = colliderShape;
		SBodyID newId = m_bodyNextId++;
		m_bodies[newId] = std::move(newRigidBody);
		// 增量基准 = 建体时的位姿, 第一帧取到的增量就是 0
		// ★ 旋转基准要存【归一化后】的值, 才跟 Bullet 里的实际旋转一致
		m_prevPos[newId] = pos;
		m_prevRot[newId] = (glm::dot(rot, rot) > 1e-8f)
			? glm::normalize(rot)
			: glm::quat(1.f, 0.f, 0.f, 0.f);
		return newId;
	}

	SBodyID S_BulletPhysicsAPI::CreateTrigger(const glm::vec3& pos, const glm::quat& rot, SColliderID colliderShape) {
		auto it = m_colliders.find(colliderShape);
		if (it == m_colliders.end() || !it->second) {
			std::cerr << "[Physics] CreateTrigger: invalid collider id " << colliderShape << std::endl;
			return 0;
		}
		btCollisionShape* shape = it->second.get();
		auto newTrigger = std::make_unique<btGhostObject>();
		newTrigger->setCollisionShape(shape);
		newTrigger->setCollisionFlags(newTrigger->getCollisionFlags() | btCollisionObject::CF_NO_CONTACT_RESPONSE);
		btTransform startTransform;
		startTransform.setIdentity();
		startTransform.setOrigin(btVector3(pos.x, pos.y, pos.z));
		// ★ rotation 以前【完全没用】-> 刚体旋转永远是单位四元数,
		//   而 m_prevRot 记的是 rot -> 第一帧会算出一个假的旋转增量。
		// ★ btQuaternion 的构造顺序是 (x, y, z, w), 跟 glm::quat 的 (w, x, y, z) 正好相反
		btQuaternion q(rot.x, rot.y, rot.z, rot.w);
		if (q.length2() > 1e-8f) {
			q.normalize();
		}
		else {
			q = btQuaternion(0, 0, 0, 1);   // 退化四元数 -> 当单位四元数
		}
		startTransform.setRotation(q);
		newTrigger->setWorldTransform(startTransform);
		m_dynamicsWorld->addCollisionObject(newTrigger.get());
		m_objectCollider[newTrigger.get()] = colliderShape;
		SBodyID newId = m_bodyNextId++;
		m_triggers[newId] = std::move(newTrigger);
		m_triggerByCollider[colliderShape] = newId;
		return newId;
	}

	SColliderID S_BulletPhysicsAPI::CreateCollider(const SColliderDesc& cdesc) {
		std::unique_ptr<btCollisionShape> newCollider;
		switch (cdesc.shape) {
		case SColliderShape::Box: {
			const btVector3 h = { cdesc.halfExtents.x,cdesc.halfExtents.y,cdesc.halfExtents.z };
			newCollider = std::make_unique<btBoxShape>(h);
			break;
		}
		case SColliderShape::Sphere: {
			newCollider = std::make_unique<btSphereShape>(cdesc.radius);
			break;
		}
		case SColliderShape::Capsule: {
			newCollider = std::make_unique<btCapsuleShape>(cdesc.radius, cdesc.height);
			break;
		}
		}
		SColliderID newId = m_colliderNextId++;
		m_colliders[newId] = std::move(newCollider);
		return newId;
	}

	// 物理世界的权威位姿(绝对值)
	void S_BulletPhysicsAPI::GetBodyTransform(SBodyID bodyId, glm::vec3& pos, glm::quat& rot) {
		auto it = m_bodies.find(bodyId);
		if (it == m_bodies.end()) return;
		btTransform trans = it->second->getWorldTransform();
		btVector3 p = trans.getOrigin();
		btQuaternion r = trans.getRotation();
		pos = glm::vec3(p.x(), p.y(), p.z());
		rot = glm::quat(r.w(), r.x(), r.y(), r.z());
	}
	SMoveCommand S_BulletPhysicsAPI::GetBodyDelta(SBodyID bodyId) {
		SMoveCommand cmd;
		auto it = m_bodies.find(bodyId);
		if (it == m_bodies.end()) return cmd;

		btTransform trans = it->second->getWorldTransform();
		btVector3 p = trans.getOrigin();
		btQuaternion r = trans.getRotation();
		const glm::vec3 curPos(p.x(), p.y(), p.z());
		const glm::quat curRot(r.w(), r.x(), r.y(), r.z());

		auto pit = m_prevPos.find(bodyId);
		auto rit = m_prevRot.find(bodyId);
		if (pit == m_prevPos.end() || rit == m_prevRot.end()) return cmd;

		cmd.deltaPos = curPos - pit->second;
		// 相对旋转 = 当前旋转 * 基准旋转的逆。
		// ★ 单位四元数的逆就是共轭; 基准旋转来自 Bullet, 一定是单位的。
		cmd.deltaRot = curRot * glm::conjugate(rit->second);
		pit->second = curPos;
		rit->second = curRot;
		return cmd;
	}

	// ★ transform -> 物理 的唯一入口
	void S_BulletPhysicsAPI::SetBodyTransform(SBodyID bodyId, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity) {
		auto it = m_bodies.find(bodyId);
		if (it == m_bodies.end() || !m_dynamicsWorld) return;
		btRigidBody* body = it->second.get();

		btTransform t;
		t.setIdentity();
		t.setOrigin(btVector3(pos.x, pos.y, pos.z));
		btQuaternion q(rot.x, rot.y, rot.z, rot.w);
		if (q.length2() > 1e-8f) {
			q.normalize();
		}
		else {
			q = btQuaternion(0, 0, 0, 1);
		}
		t.setRotation(q);

		body->setWorldTransform(t);

		if (resetVelocity) {
			body->setLinearVelocity(btVector3(0, 0, 0));
			body->setAngularVelocity(btVector3(0, 0, 0));
			body->clearForces();
		}

		// ★ 静态体搬家后必须刷新 broadphase 的 AABB,
		//   否则碰撞检测还在拿旧位置算 -> 画面上桌子动了, 碰撞盒还在原地
		m_dynamicsWorld->updateSingleAabb(body);

		// ★ teleport 不是"物理运动", 增量基准必须一起推到新位姿,
		//   否则这次瞬移的距离会被算进下一帧的增量里
		m_prevPos[bodyId] = pos;
		m_prevRot[bodyId] = rot;
	}

	void S_BulletPhysicsAPI::SetTriggerTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot)
	{
		auto it = m_triggers.find(id);
		if (it == m_triggers.end() || !m_dynamicsWorld) return;
		btGhostObject* body = it->second.get();

		btTransform t;
		t.setIdentity();
		t.setOrigin(btVector3(pos.x, pos.y, pos.z));
		btQuaternion q(rot.x, rot.y, rot.z, rot.w);
		if (q.length2() > 1e-8f) {
			q.normalize();
		}
		else {
			q = btQuaternion(0, 0, 0, 1);
		}
		t.setRotation(q);
		body->setWorldTransform(t);
		body->setInterpolationWorldTransform(t);
		body->activate();
		m_dynamicsWorld->updateSingleAabb(body);
	}

	// ★ 运动意图 -> 物理: 角速度交给 Bullet 去积分,
	//   不是我们自己转 transform(那样物理根本不知道, 一碰就穿帮)
	void S_BulletPhysicsAPI::SetBodyAngularVelocity(SBodyID bodyId, const glm::vec3& angVel) {
		auto it = m_bodies.find(bodyId);
		if (it == m_bodies.end()) return;
		btRigidBody* body = it->second.get();
		body->setAngularVelocity(btVector3(angVel.x, angVel.y, angVel.z));
		if (angVel.x != 0.f || angVel.y != 0.f || angVel.z != 0.f) {
			body->activate();
		}
	}

	void S_BulletPhysicsAPI::SetBodyLinearVelocity(SBodyID bodyId, const glm::vec3& linVel) {
		auto it = m_bodies.find(bodyId);
		if (it == m_bodies.end()) return;
		it->second->setLinearVelocity(btVector3(linVel.x, linVel.y, linVel.z));
	}

	// ★ 构造/析构定义放在这里 —— 这个文件 include 了 btBulletDynamicsCommon.h,
	//   Bullet 类型在这里才是完整的(头文件里只有前向声明)
	S_BulletPhysicsAPI::S_BulletPhysicsAPI() = default;
	S_BulletPhysicsAPI::~S_BulletPhysicsAPI() {
		// ★ 析构里也要按正确顺序清一遍(Shutdown() 不一定会被调用):
		//   world -> bodies -> shapes
		m_dynamicsWorld.reset();
		m_bodies.clear();
		m_triggers.clear();
		m_colliders.clear();
	}

	void S_BulletPhysicsAPI::PopTriggerEvents(std::vector<STriggerEvent>& out) {
		for (auto& [trigColliderId, triggerId] : m_triggerByCollider) {
			auto git = m_triggers.find(triggerId);
			if (git == m_triggers.end()) continue;
			btGhostObject* ghost = git->second.get();
			std::set<SColliderID> current;
			for (int i = 0; i < ghost->getNumOverlappingObjects(); ++i) {
				btCollisionObject* obj = ghost->getOverlappingObject(i);
				auto oit = m_objectCollider.find(obj);
				if (oit == m_objectCollider.end()) continue;
				SColliderID otherId = oit->second;
				if (m_triggerByCollider.count(otherId)) continue;
				current.insert(otherId);
			}
			auto& prev = m_triggerPrevOverlap[triggerId];
			for (SColliderID other : current) {
				out.push_back({ trigColliderId, other,
					prev.count(other) ? SCollideState::Stay : SCollideState::Enter });
			}
			for (SColliderID other : prev) {
				if (!current.count(other))
					out.push_back({ trigColliderId, other, SCollideState::Exit });
			}
			prev = current;
		}
	}

	void* S_BulletPhysicsAPI::GetColliderFromID(SColliderID id) {
		auto it = m_colliders.find(id);
		return it == m_colliders.end() ? nullptr : static_cast<void*>(it->second.get());
	}

	void* S_BulletPhysicsAPI::GetRigidbodyFromID(SBodyID id) {
		auto it = m_bodies.find(id);
		return it == m_bodies.end() ? nullptr : static_cast<void*>(it->second.get());
	}

	void* S_BulletPhysicsAPI::GetTriggerFromID(SBodyID id) {
		auto it = m_triggers.find(id);
		return it == m_triggers.end() ? nullptr : static_cast<void*>(it->second.get());
	}
}