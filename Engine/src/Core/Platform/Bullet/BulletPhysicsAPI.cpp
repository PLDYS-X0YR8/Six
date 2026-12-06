#include "spch.h"
#include "BulletPhysicsAPI.h"
#include <btBulletDynamicsCommon.h>
// ★ btBulletDynamicsCommon.h 里【不含】 btGhostObject.h,
//   而 m_triggers 存的是 unique_ptr<btGhostObject> ——
//   删除器需要完整类型, 否则报 C2027 + C2338(不能 delete 不完整类型)。
#include <BulletCollision/CollisionDispatch/btGhostObject.h>
#include <BulletCollision/CollisionShapes/btCompoundShape.h>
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
		if (it == m_colliders.end() || !it->second.compound) {
			std::cerr << "[Physics] CreateBody: invalid collider id " << colliderShape << std::endl;
			return 0;
		}
		btCollisionShape* shape = it->second.compound.get();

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
		if (it == m_colliders.end() || !it->second.compound) {
			std::cerr << "[Physics] CreateTrigger: invalid collider id " << colliderShape << std::endl;
			return 0;
		}
		btCollisionShape* shape = it->second.compound.get();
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

	// ★ 建内层形状(不含 origin 偏移 —— 偏移由外层 compound 承担)
	static std::unique_ptr<btCollisionShape> MakeInnerShape(const SColliderParams& p) {
		switch (p.shape) {
		case SColliderShape::Box: {
			const btVector3 h = { p.extents.x, p.extents.y, p.extents.z };
			return std::make_unique<btBoxShape>(h);
		}
		case SColliderShape::Sphere:
			return std::make_unique<btSphereShape>(p.radius);
		case SColliderShape::Capsule:
			return std::make_unique<btCapsuleShape>(p.radius, p.height);
		}
		return std::make_unique<btBoxShape>(btVector3(0.5f, 0.5f, 0.5f));
	}

	// ★ 碰撞体 = compound(带 origin 偏移) 包一个内层形状。
	//   之前 origin 被整个丢掉了 —— CreateCollider 压根没读它,
	//   所以 Inspector 里拖 origin 一点反应都没有。
	SColliderID S_BulletPhysicsAPI::CreateColliderInternal(const SColliderParams& p) {
		SColliderEntry e;
		e.inner = MakeInnerShape(p);
		btTransform t;
		t.setIdentity();
		t.setOrigin(btVector3(p.origin.x, p.origin.y, p.origin.z));
		auto* compound = new btCompoundShape();
		compound->addChildShape(t, e.inner.get());
		e.compound.reset(compound);
		SColliderID newId = m_colliderNextId++;
		m_colliders[newId] = std::move(e);
		return newId;
	}

	SColliderID S_BulletPhysicsAPI::CreateCollider(const SColliderDesc& cdesc) {
		SColliderParams p;
		p.shape = cdesc.shape;
		p.origin = cdesc.origin;
		p.extents = cdesc.extents;
		p.radius = cdesc.radius;
		p.height = cdesc.height;
		return CreateColliderInternal(p);
	}

	// ★ 换碰撞体的形状 + origin 偏移(尺寸/半径/高度变了走这条)
	bool S_BulletPhysicsAPI::UpdateCollider(SColliderID id, const SColliderParams& p) {
		auto it = m_colliders.find(id);
		if (it == m_colliders.end() || !it->second.compound) return false;
		SColliderEntry& e = it->second;
		// ★ 顺序很重要: 先把 compound 的子形状指针换成新的,
		//   再释放旧 inner —— 反过来的话 compound 会短暂指向已释放的内存。
		std::unique_ptr<btCollisionShape> newInner = MakeInnerShape(p);
		btCompoundShape* comp = e.compound.get();
		// ★ getChildShape() 返回的是【指针值】, 不能通过它赋值(左值缺失)——
		//   要换子形状得走 getChildList()
		comp->getChildList()[0].m_childShape = newInner.get();
		btTransform t;
		t.setIdentity();
		t.setOrigin(btVector3(p.origin.x, p.origin.y, p.origin.z));
		// ★ 用 updateChildTransform 而不是 getChildTransform ——
		//   它会顺带更新 local aabb 和 dynamic tree
		comp->updateChildTransform(0, t, true);
		e.inner = std::move(newInner);
		comp->recalculateLocalAabb();
		// ★ 用到它的 body/trigger 必须换上新形状并刷新 AABB,
		//   否则碰撞检测还在拿旧形状算 -> 画面上盒子变了, 碰撞还是老尺寸
		RefreshColliderUsers(id);
		return true;
	}

	void S_BulletPhysicsAPI::RefreshColliderUsers(SColliderID id) {
		if (!m_dynamicsWorld) return;
		auto cit = m_colliders.find(id);
		if (cit == m_colliders.end() || !cit->second.compound) return;
		btCollisionShape* shape = cit->second.compound.get();
		for (auto& kv : m_bodies) {
			btRigidBody* body = kv.second.get();
			auto oit = m_objectCollider.find(body);
			if (oit == m_objectCollider.end() || oit->second != id) continue;
			body->setCollisionShape(shape);
			body->updateInertiaTensor();
			m_dynamicsWorld->updateSingleAabb(body);
		}
		for (auto& kv : m_triggers) {
			btGhostObject* trig = kv.second.get();
			auto oit = m_objectCollider.find(trig);
			if (oit == m_objectCollider.end() || oit->second != id) continue;
			trig->setCollisionShape(shape);
			m_dynamicsWorld->updateSingleAabb(trig);
		}
	}

	// ★ 拆除刚体 —— is_trigger 切换时要把旧的拆了重建
	void S_BulletPhysicsAPI::RemoveBody(SBodyID id) {
		auto it = m_bodies.find(id);
		if (it == m_bodies.end()) return;
		if (m_dynamicsWorld) m_dynamicsWorld->removeRigidBody(it->second.get());
		m_objectCollider.erase(it->second.get());
		m_prevPos.erase(id);
		m_prevRot.erase(id);
		m_bodies.erase(it);
	}

	void S_BulletPhysicsAPI::RemoveTrigger(SBodyID id) {
		auto it = m_triggers.find(id);
		if (it == m_triggers.end()) return;
		if (m_dynamicsWorld) m_dynamicsWorld->removeCollisionObject(it->second.get());
		m_objectCollider.erase(it->second.get());
		for (auto mit = m_triggerByCollider.begin(); mit != m_triggerByCollider.end(); ) {
			if (mit->second == id) mit = m_triggerByCollider.erase(mit); else ++mit;
		}
		m_triggerPrevOverlap.erase(id);
		m_triggers.erase(it);
	}

	// ★ 还有 body/trigger 在用就不能删形状 —— 删了它们就指向悬垂内存了
	bool S_BulletPhysicsAPI::RemoveCollider(SColliderID id) {
		for (const auto& kv : m_objectCollider) {
			if (kv.second == id) return false;
		}
		m_triggerByCollider.erase(id);
		m_colliders.erase(id);
		return true;
	}

	void S_BulletPhysicsAPI::SetBodyMass(SBodyID id, float mass) {
		auto it = m_bodies.find(id);
		if (it == m_bodies.end()) return;
		btRigidBody* body = it->second.get();
		if (body->getInvMass() == 0) return;   // 静态体的质量归 isStatic 管
		btVector3 inertia(0, 0, 0);
		if (body->getCollisionShape()) body->getCollisionShape()->calculateLocalInertia(mass, inertia);
		body->setMassProps(mass, inertia);
		body->updateInertiaTensor();
		body->activate();
	}

	void S_BulletPhysicsAPI::SetBodyFriction(SBodyID id, float friction) {
		auto it = m_bodies.find(id);
		if (it == m_bodies.end()) return;
		it->second->setFriction(friction);
	}

	// ★ static <-> dynamic 实时切换:
	//   加/去 CF_STATIC_OBJECT flag + 重算质量属性(质量归零才不会受重力)
	void S_BulletPhysicsAPI::SetBodyStatic(SBodyID id, bool isStatic, float mass) {
		auto it = m_bodies.find(id);
		if (it == m_bodies.end()) return;
		btRigidBody* body = it->second.get();
		const bool wasStatic = (body->getCollisionFlags() & btCollisionObject::CF_STATIC_OBJECT) != 0;
		if (wasStatic == isStatic) return;
		if (isStatic) {
			body->setCollisionFlags(body->getCollisionFlags() | btCollisionObject::CF_STATIC_OBJECT);
			body->setMassProps(0.f, btVector3(0, 0, 0));
			body->setLinearVelocity(btVector3(0, 0, 0));
			body->setAngularVelocity(btVector3(0, 0, 0));
			body->clearForces();
		}
		else {
			body->setCollisionFlags(body->getCollisionFlags() & ~btCollisionObject::CF_STATIC_OBJECT);
			btVector3 inertia(0, 0, 0);
			if (body->getCollisionShape()) body->getCollisionShape()->calculateLocalInertia(mass, inertia);
			body->setMassProps(mass, inertia);
			body->updateInertiaTensor();
			body->setCcdMotionThreshold(0.1f);
			body->setCcdSweptSphereRadius(0.1f);
		}
		body->activate();
		if (m_dynamicsWorld) m_dynamicsWorld->updateSingleAabb(body);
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

	void S_BulletPhysicsAPI::SetGravity(const glm::vec3& gravity)
	{
		m_dynamicsWorld->setGravity(btVector3(gravity.x, gravity.y, gravity.z));
	}

	glm::vec3 S_BulletPhysicsAPI::GetGravity()
	{
		btVector3 gravity = m_dynamicsWorld->getGravity();
		return glm::vec3(gravity.x(), gravity.y(), gravity.z());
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
		if (it == m_colliders.end() || !it->second.compound) return nullptr;
		return static_cast<void*>(it->second.compound.get());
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