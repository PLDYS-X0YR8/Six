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
		m_shapes.clear();
		m_solver.reset();
		m_dispatcher.reset();
		m_broadphase.reset();
		m_collisionConfig.reset();
	}

	SBodyID S_BulletPhysicsAPI::CreateBody(const glm::vec3& pos, const glm::vec3& size, float mass, bool isStatic, float friction) {
		std::unique_ptr<btBoxShape> shape = std::make_unique<btBoxShape>(btVector3(size.x * 0.5f, size.y * 0.5f, size.z * 0.5f));
		btVector3 localInertia(0, 0, 0);
		if (!isStatic) shape->calculateLocalInertia(mass, localInertia);

		btRigidBody::btRigidBodyConstructionInfo rigidBodyCI(isStatic ? 0.0f : mass, nullptr, shape.get(), localInertia);
		auto newRigidBody = std::make_unique<btRigidBody>(rigidBodyCI);
		newRigidBody->setFriction(friction);

		btTransform startTransform;
		startTransform.setIdentity();
		startTransform.setOrigin(btVector3(pos.x, pos.y, pos.z));
		newRigidBody->setWorldTransform(startTransform);

		if (!isStatic) {
			newRigidBody->setCcdMotionThreshold(0.1f);
			newRigidBody->setCcdSweptSphereRadius(0.1f);
		}

		m_dynamicsWorld->addRigidBody(newRigidBody.get());
		SBodyID newId = m_nextId++;
		m_bodies[newId] = std::move(newRigidBody);
		m_shapes.push_back(std::move(shape));
		// 增量基准 = 建体时的位姿, 第一帧取到的增量就是 0
		m_prevPos[newId] = pos;
		m_prevRot[newId] = glm::quat(1.f, 0.f, 0.f, 0.f);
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

	// ★ 取增量: 自上次取走以后刚体移动了多少。
	//   一次性消费语义 —— 取完就把基准推到当前位姿, 再取一次就是 0。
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

		// 推进基准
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
		// ★ btQuaternion 的构造顺序是 (x, y, z, w), 跟 glm::quat 的 (w, x, y, z) 正好相反
		//   —— 写反了不会报错, 只会得到一个"转错了轴"的旋转, 非常难查
		btQuaternion q(rot.x, rot.y, rot.z, rot.w);
		// ★ 归一化前必须查长度:
		//   Bullet 的 normalize() 非 SSE 路径是 `*this /= length()`(btQuaternion.h:404),
		//   length() 为 0 时会踩 operator/= 里的 btAssert(s != 0) -> __debugbreak()
		//   -> 进程以 0x80000003 退出, 而且 printf 的内容因为 stdout 全缓冲全丢了,
		//   现场看起来就是"莫名其妙闪退"。
		//   退化四元数(长度 0)一律按单位四元数处理, 不能直接丢给 Bullet。
		if (q.length2() > 1e-8f) {
			q.normalize();
		}
		else {
			q = btQuaternion(0, 0, 0, 1);
		}
		t.setRotation(q);

		body->setWorldTransform(t);
		// 插值变换也要一起改, 否则渲染会拖出一段残影
		body->setInterpolationWorldTransform(t);
		// ★ CreateBody 里 motion state 传的是 nullptr, 这里必须判空
		if (body->getMotionState()) body->getMotionState()->setWorldTransform(t);

		if (resetVelocity) {
			body->setLinearVelocity(btVector3(0, 0, 0));
			body->setAngularVelocity(btVector3(0, 0, 0));
			body->clearForces();
		}
		// 刚体可能处于 sleep 状态, 改了变换要唤醒它, 否则它会无视这次移动
		body->activate();

		// ★ 静态体搬家后必须刷新 broadphase 的 AABB,
		//   否则碰撞检测还在拿旧位置算 -> 画面上桌子动了, 碰撞盒还在原地
		m_dynamicsWorld->updateSingleAabb(body);

		// ★ teleport 不是"物理运动", 增量基准必须一起推到新位姿,
		//   否则这次瞬移的距离会被算进下一帧的增量里
		m_prevPos[bodyId] = pos;
		m_prevRot[bodyId] = rot;
	}

	// ★ 运动意图 -> 物理: 角速度交给 Bullet 去积分,
	//   不是我们自己转 transform(那样物理根本不知道, 一碰就穿帮)
	void S_BulletPhysicsAPI::SetBodyAngularVelocity(SBodyID bodyId, const glm::vec3& angVel) {
		auto it = m_bodies.find(bodyId);
		if (it == m_bodies.end()) return;
		btRigidBody* body = it->second.get();
		body->setAngularVelocity(btVector3(angVel.x, angVel.y, angVel.z));
		// ★ 必须唤醒刚体:
		//   Bullet 的休眠判定看的是 (线速度² + 角速度²) < 休眠阈值²(0.8²=0.64),
		//   而 0.2 rad/s 的角速度平方只有 0.04 —— 远低于阈值,
		//   所以刚体落地以后 deactivationTime 会一直累加, 反复进入 ISLAND_SLEEPING,
		//   角速度就不再被积分, 自转会莫名其妙地停掉。
		//   activate() 顺便把 m_deactivationTime 清零, 等于"电机一通电刚体就醒着"。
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
		m_shapes.clear();
	}
}